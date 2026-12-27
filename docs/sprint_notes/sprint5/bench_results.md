# Sprint 5 · CS1 endurance results

27 December 2026 · NUCLEO-H753ZI and Jetson Nano · Bench candidate

## Scope

The Jetson reader delivered 840,000 consecutive-frame observations across **two separate runs**. Each run crossed the MCU timestamp rollover once. The gap between the capture windows is outside the measurement. Neither test establishes uninterrupted service across both windows.

| Capture | Jetson sequence range | MCU span | Host span | MCU rate | Maximum jitter | Result |
| --- | --- | ---: | ---: | ---: | ---: | --- |
| Smoke | 4,161–7,160 | 29.997 s | 29.973 s | 99.977 Hz | 1 ms | 3,000 consecutive packets |
| T09 | 46,103 through first break | — | — | — | — | Stopped at index 13,576 |
| T15 hour | 151,626–531,625 | 3,801.306 s | 3,797.637 s | 99.965 Hz | 10 ms | 380,000 consecutive packets |
| T15 wrap | 543,462–1,003,461 | 4,601.588 s | 4,597.100 s | 99.965 Hz | 1 ms | 460,000 consecutive packets |

The reader excluded 128 warmup packets per capture. All three completed streams had p99 absolute interval jitter of zero at the MCU's millisecond resolution. A 10 ms peak jitter is consistent with a 20 ms acquisition interval. Consecutive SPI sequence numbers alone cannot establish that every IMU sample was transmitted. No one-way latency is inferred from the two clocks.

## T09 exception

The reader received 59,678 followed by 59,685. Six packet IDs were absent. The test ended before its 600-second measurement target. The transcript cannot determine where those packets were lost. Keep this attempt in the record. Check kernel messages, IRQ and SPI call deltas, source skips and MCU timeouts over the same time interval. A clean long capture with aligned evidence may support the delivery assessment independently. It cannot explain the earlier loss.

## Deployment and evidence

The CS1 device tree rebuilt from the existing CS0 test image matched the deployed binary. The driver was bound to spi0.1, using GPIO200 and a 1 MHz maximum clock. Reproduction depends on the same board-specific starting image.

- CS0 input SHA-256 `4e45c6c06fb3ea1a405de461e361d43cb57c28453cf90480d28b0f2e0fe35a2a`
- CS1 output SHA-256 `1af058e9934aa2ec47d737f96ade5a94a2d71cda0a6aad8997bf9bfbf1741f2d`
- Jetson run IDs in table order — `s5-smoke-fHZCc5iE`, `s5-t09-Xl8EYVtG`, `s5-hour-05XnV2iL`, `s5-wrap-w0wUSJL3`

The Phase 1 UART excerpt contains 80 IPC snapshots with no reported timeouts, errors, recoveries, NSS blocks, skips, stale samples or rejections. Its last displayed DONE count is 27,365. The recorder reported 441 valid pairs among 527 records and 85 discontinuities. The excerpt cannot establish continuous attitude validity through the long runs.

## Release decision

These figures come from terminal output. Preserve the raw CSVs and identify the firmware hash for each window before attributing the endurance results to a specific binary. From the laptop repository root, run `python3 tools/sprint5/qualification/closeout.py` with the original captures available. Review each result, especially missing or ambiguous UART matches. A missing log cannot be recreated from the six-axis packets.

The T15 reader checks passed. Full-system health over those windows, T09 loss classification, same-boot recovery, queue and workqueue pressure, the prior unexpected boot, reference accuracy and release CI still require evidence or explicitly approved scope decisions. See the [validation plan](validation_plan.md) and [qualification procedure](qualification.md).
