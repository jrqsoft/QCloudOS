# Contributing to Q-Cloud OS (QCOS)

Thank you for your interest in Q-Cloud OS! Because replacing legacy loader overhead across real-world Linux workloads is too big for a single developer, contributions are focused on small, verifiable milestones rather than rewriting everything at once.

## How to Help Right Now (v0.1 Scope)

1. **CLI Table Builder (`motor.tbl`)**: Write a small zero-dependency C11 tool to pack descriptors (`48b size + 16b control`) into `motor.tbl` with the FNV-1a 64-bit checksum.
2. **Standardized Benchmark Harness**: Build a reproducible `clock_gettime` / `RDTSC` suite comparing resident opcode dispatch against `dlopen` and `fork+exec` under the same workload.
3. **Edge-Case & Policy Tests**: Add automated tests verifying `root`/`user` boundaries (`O_NOFOLLOW`, ownership checks, blocking non-root `L1`/`L2` resident pins, checksum corruption).
4. **Target Workload Wrappers**: Pick a small, high-frequency routine or library (`5–10` hot paths) and document real cycle/latency deltas.

## Rules of Engagement

* **Language & Style**: Keep core code in C11 with zero external dependencies. It must compile cleanly with `-O3 -std=c11 -Wall -Wextra`.
* **Honest Benchmarks**: Always publish hardware specs, compiler flags, and distinguish clearly between *in-process dispatch* and *isolated process spawn*.
* **No Unverified Claims**: Pull requests touching performance or security must include reproducible test commands.

## Opening a PR

1. Fork the repository and create a branch (`feat/your-topic`).
2. Run the build and your test harness locally.
3. Open a Pull Request describing the change, the problem it solves, and the measured impact.

## License

By contributing, you agree that your contributions will be licensed under the MIT License.
