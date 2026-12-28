<p align="center">
  <img src="assets/qcloudos-banner.jpg" alt="Q-Cloud OS — Cut the loader tax. Keep the hot path resident." width="520" />
</p>

<h1 align="center">Q-Cloud Operating System (Q-Cloud OS / QCOS)</h1>

<p align="center">
  <strong>Cut the loader tax. Keep the hot path resident.</strong><br/>
  <a href="https://github.com/jrqsoft/QCloudOS/releases/latest"><strong>Download v0.2 (Bootable VM ISO &amp; Static Binary)</strong></a> ·
  <a href="RELEASE.md">Release Notes</a> ·
  <a href="vm/README.md">Run in QEMU VM</a> ·
  <a href="BENCHMARK.md">Benchmark (Antigravity)</a> ·
  <a href="BENCHMARK-MUSE.md">Benchmark (Muse)</a>
</p>

Q-Cloud OS is a bare-metal, C11-based resident execution engine and opcode dispatcher designed to eliminate repeated executable header parsing, process-spawn overhead, and redundant memory cycles in high-volume cloud and edge workloads.

Built for scale: saving microseconds per call barely shows up on a home PC, but across billions of daily dispatches in a data center, it translates directly into fewer wasted CPU cycles and lower power draw.

---

## Core Design

* **Single 64-bit packed descriptor:**
  * `bits 63..16` (48 bits): Routine, module, or block size (up to 256 TiB).
  * `bits 15..0` (16 bits): Lifecycle and placement flags (`RAM` / `L3` / `L2` / `L1` residency hints, permanent vs. unload-on-exit, shared library/DLL mode, `root`/`user` context, reference-counted pinning).
* **Contiguous command stream:** `[len][opcode][arg]` terminated by `len == 0`—single-pass sequential parsing with no heavyweight middleware.
* **Native Linux boundary for policy:** Uses the existing `root` / `user` directory and filesystem permission model instead of inventing a new RBAC layer.
  * `/etc/jrq-motor/motor.tbl` (`root`-owned, verified via `O_NOFOLLOW`, `fstat`, and FNV-1a 64-bit checksum).
  * User policy directories can only **restrict**—never escalate privileges or force L1/L2 residency.
* **Cache-line friendly entries:** Each `jq_tbl_entry_t` is exactly **32 bytes** (two entries per 64-byte cache line).

---

## Architecture Overview

```text
Offset  Size   Field
0x00    8 B    magic      ("JRQMTBL\0")
0x08    2 B    version    (1)
0x0A    2 B    hdr_flags  (domain bit: root=0 / user=1)
0x0C    4 B    entry_cnt  (number of descriptors)
0x10    8 B    table_len  (total file size in bytes)
0x18    8 B    checksum64 (FNV-1a 64-bit payload checksum)
0x20    ...    entries[entry_cnt]  (32 bytes each)
```

## Measured bench (2026-12-28, honest numbers)

- Launching `/bin/true` (does nothing): **891 us per spawn** — ELF header parsing, mapping, dynamic linking ceremony.
- Resident motor dispatch: **1,000,001 commands in 32.22 ms**, including reading a 17 MB command stream.
- Table call: **1,000,000 calls in 3.84 ms** (3.84 ns/call).
- `tools/elf2qos.py` strips the ELF header: `/bin/true` 26,936 bytes -> `true.qos` 10,802 bytes (`.text` 10,786).

The user gains speed. The cloud gains servers off the plug.

See [BENCHMARK.md](BENCHMARK.md) for the full independent verification report (`fork+execve`, `dlopen/dlclose`, `fread` vs `mmap` zero-copy, W^X resident table, real C11 `.qos` execution, and Amdahl fleet impact).

---

## Quick Start & Self-Contained Validation

```bash
# Build everything (C11, zero dependencies, -Wall -Wextra -Werror) and run all tests
make test

# Run the standardized benchmark suite on your hardware
make bench

# Launch the interactive validation menu (policy tests, real C11 .qos W^X execution, live bench)
make demo

# Build a single self-contained ~740 KB static Linux x86_64 binary
make static
./build/qcos-demo-static --all

# Build a minimal bootable Linux x86_64 VM ISO (VirtualBox / VMware / QEMU)
make iso
```

Or run via Docker:

```bash
docker build -t qcloudos .
docker run -it --rm qcloudos
```

## License

MIT
