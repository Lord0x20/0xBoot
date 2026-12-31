# Benchmarks

QEMU q35, 128M, TCG (no KVM), 2026-12-28. Numbers are only for comparing our own changes.

| what | time |
|---|---|
| `make run`: wall from qemu start to exit (firmware -> Linux -> /init) | 5.4-5.7 s |
| kernel: kmsg `Run /init as init process` (from kernel start) | 2.65 s |
| `make test`: selftest + reboot 0xCF9 | ~0.09 s |

Once an X230 shows up: measure TSC from reset to the kernel jump, and from reset to the
first kernel line, against stock firmware.
