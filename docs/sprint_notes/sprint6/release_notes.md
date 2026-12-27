# Sprint 6 — IPC Bridge system evaluation

This documentation release consolidates the STM32H753ZI and Jetson Nano bench results, traces a sample from acquisition to Linux userspace and provides a hardware-free path through the host tests. The runtime implementation remains at the v0.5-sprint5 baseline.

## Results worth reproducing

- The Jetson reader received 380,000 and 460,000 consecutive packets in two separate runs at 99.965 Hz. Each crossed one timestamp rollover.
- The optimized STM32 build recorded 49.90% and 60.35% CPU idle under two reporting delays. Its text section was 41.2% smaller than Debug.
- In the Release capture, all six motion channels matched across 23 overlapping UART and SPI packets. The laptop recorded 951 valid paired estimates after initialization.
- A three-second reader pause produced a 187-packet gap. The reader then observed 1,000 consecutive intervals.

## Scope and limitations

A separate transport run stopped after six missing sequence numbers. End-to-end delivery accounting, same-boot recovery, interrupt coalescing, an unexpected boot and power sequencing remain unresolved. Estimator agreement has no independent angle reference. This release documents a bench prototype without flight qualification.

## Getting started

Run `sh tools/sprint5/verify.sh` and `python3 tools/sprint5/qualification/test_analysis.py` from the repository root. See `docs/sprint_notes/sprint6/sprint6.md` for the final report, benchmark chart, reproduction guide and T01–T16 assessment.
