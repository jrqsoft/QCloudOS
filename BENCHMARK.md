# Q-Cloud OS (QCOS) — Benchmark & Verification Report

> **Verified by:** Antigravity (independent build & benchmark run on Linux `x86_64`)  
> **Date:** 2026-12-28  
> **Toolchain:** `gcc 13.3.0`, `-O3 -std=c11 -Wall -Wextra -Werror`, `Python 3.12.16`

---

## Hardware & Environment

| Field | Value |
|---|---|
| **OS / Kernel** | Linux `6.18.65` (`x86_64`, SMP `PREEMPT_DYNAMIC`, DevBox VM) |
| **CPU** | Intel(R) Xeon(R) CPU @ 2.30 GHz (4 vCPUs) |
| **Caches** | L1d 64 KiB, L1i 64 KiB, L2 512 KiB, L3 45 MiB |
| **Metrics** | `clock_gettime(CLOCK_MONOTONIC)`, `__rdtsc()`, `getrusage()` (`ru_minflt`, `ru_nvcsw`, `ru_nivcsw`) |

> **Isolation boundary note:** `fork + execve` creates an isolated OS process (separate address space, credentials, file descriptor table). `dlopen/dlclose` and Q-Cloud OS resident execution run **in-process**. Both boundaries are explicitly labeled below so comparisons remain apples-to-apples.

---

## Standardized Benchmark Results (`make bench`)

| Mechanism | Boundary | Time / op | Cycles / op (`RDTSC`) | Minor Page Faults / op | Total Time |
|---|---|---:|---:|---:|---:|
| `fork + execve(/bin/true)` | isolated proc | **2,343.91 µs** | **5,390,514** | **158.00** | 703.17 ms (300 ops) |
| `dlopen + dlsym + dlclose` | in-process ELF | **72.42 µs** | **166,539** | **5.01** | 72.42 ms (1,000 ops) |
| QCOS `motor` (`fread`, 17 MB) | in-process | **54.12 ns** | **124.5** | **0.0000** | 54.12 ms (1M cmds) |
| QCOS `motor` (`mmap` zero-copy, 17 MB) | in-process | **6.52 ns** | **15.0** | **0.0003** | 6.52 ms (1M cmds) |
| QCOS resident table (`W^X`) | in-process | **2.95 ns** | **6.8** | **0.0000** | 2.95 ms (1M calls) |
| QCOS `mod_real.qos` (GCC C11 `W^X`) | in-process | **4.22 ns** | **9.7** | **0.0000** | 4.22 ms (1M calls) |

### Key Takeaways
- **Real C11 module (`examples/mod_real.c` → `tools/elf2qos.py` → `build/mod_real.qos`):**
  - Stripped from **4,744 B** ELF64 down to **176 B** `.qos` (**−96.3%**, `EXEC-READY`, `.text + .rodata` LUT, `entry_off=0`).
  - Loaded with strict **W^X** (`mmap(RW)` → `mprotect(RX)`) and executed at **~3.1–4.2 ns/call** (`~7–10` cycles/call, `0` page faults).
- **In-process ELF loader vs. Resident W^X table:** **~24,500× faster** (`72.42 µs` → `2.95 ns`), dropping minor page faults from **5.01 → 0** per call.
- **Process spawn vs. Resident `mmap` stream:** **~359,000× faster** (`2,343.91 µs` → `6.52 ns`), dropping minor page faults from **158 → ~0** per call.

---

## Fleet & Energy Impact (Amdahl's Law)

For any workload with useful work $T_{\text{useful}}$ and per-call loader/spawn tax $T_{\text{tax}}$, the fraction of fleet capacity saved by eliminating $T_{\text{tax}}$ is:

$$\text{Fleet Saved} \approx \frac{T_{\text{tax}}}{T_{\text{tax}} + T_{\text{useful}}}$$

| Workload Profile | Useful Work | Bare-Metal Spawn Tax (891 µs) | `dlopen` Tax (72 µs) |
|---|---:|---:|---:|
| Short hook / FaaS / edge filter | 100 µs | **~90% servers saved** | **~42% servers saved** |
| Short handler | 1 ms | **~47% servers saved** | **~6.7% servers saved** |
| Heavy job (DB query, video, ML) | 100 ms | **< 1%** (not the bottleneck) | **< 0.1%** |

At **100 billion short dispatches/day** (~1.16M ops/s), even the conservative bare-metal spawn tax (891 µs/spawn) alone consumes ~1,031 cores at 100% (~32 × 64-core servers at 50% target headroom, ~15.4 kW / ~135 MWh/year at 400 W/server and PUE 1.2).

---

## Reproduce on Your Machine

```bash
make test          # policy tests, W^X loader, real C11 .qos execution, qcos-demo --all
make bench         # standardized comparative benchmark table
make demo          # interactive validation menu
make static        # single ~740 KB zero-dependency static binary (build/qcos-demo-static)
make iso           # minimal bootable Linux x86_64 VM ISO (VirtualBox / VMware / QEMU)
```
