# Bench results and interpretation

[Final report](sprint6.md) · [Evidence inventory](audit.md) · [Original endurance record](../sprint5/bench_results.md)

The tables transcribe Sprint 5 bench summaries. Only the ELF sizes and hashes were independently rechecked from the supplied builds. Calculations below use the reported values. The chart compares separate observations, with no reconstructed time series.

![Idle time by diagnostic delay, ELF text size, and relative angle disagreement between the two estimators](benchmarks.png)

## Reader continuity

| Run | Packets | MCU span (s) | Linux span (s) | MCU rate (Hz) | Peak interval deviation (ms) | Wraps |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Debug CS1 | 64,000 | 640.204 | 639.617 | 99.967 | 10 | 0 |
| Release CS1 | 12,000 | 120.053 | 119.913 | 99.948 | 1 | 0 |
| T15 hour | 380,000 | 3,801.306 | 3,797.637 | 99.965 | 10 | 1 |
| T15 wrap | 460,000 | 4,601.588 | 4,597.100 | 99.965 | 1 | 1 |

The checker excluded 128 warmup packets per run. The rate uses (packet count − 1) / MCU span. The hour run covers 151,626–531,625 and the wrap run covers 543,462–1,003,461. The interval between them was outside both tests. Each reader window was internally consecutive.

The timestamp is a 32-bit microsecond value derived from a millisecond tick. It rolls over every 4,294.967296 seconds. A capture shorter than this can cross a wrap if it begins partway through the clock cycle. For continuous data, use unsigned differences modulo 2³². Treat a new boot as a separate session.

All four summaries reported p99 absolute interval deviation of zero at the available timestamp resolution. The 10 ms peaks show why a percentile alone can hide occasional timing excursions. A gap in source samples can coexist with consecutive transmission IDs. The MCU and host clocks have different origins and rates, so the span differences cannot measure one-way latency.

### Separate exception and recovery tests

- **T09** stopped at index 13,576 when 59,678 was followed by 59,685. The six missing IDs have no established cause. The other runs cannot resolve this failure.
- **T10** delivered 2,000 consecutive packets after restart at 99.975 Hz. Four overlapping UART reports matched on all axes. Recovery while the STM32 stays up remains open.
- **T11** paused the reader for three seconds. Sequence 43,580 was followed by 43,768, then 1,000 consecutive intervals. See the [FIFO calculation](design.md). The UART recorder also saw a new boot. Its cause and timing relative to the gap are unresolved.

## Processor and memory

The STM32 ran at 64 MHz. The reporting delay controls diagnostic output. The sensor target stayed at 100 Hz.

| Diagnostic delay | Debug idle (usable time) | Release idle (usable time) | Difference |
| --- | ---: | ---: | ---: |
| 200 ms | 14.36% (57.9 s) | 49.90% (58.6 s) | +35.54 percentage points |
| 1,000 ms | 21.62% (685.5 s) | 60.35% (749.9 s) | +38.73 percentage points |

Both Release observations exceeded the 30% idle target. These are separate runs with different durations. The comparison cannot isolate compiler optimization from every other workload difference. Across 190 reported performance windows the median window peak was 1.096 ms and the largest was 1.190 ms, including preemption. The latter consumed about 11.9% of a nominal 10 ms period. It is an observed peak, not a guaranteed execution bound.

| CubeIDE build | text (bytes) | data (bytes) | bss (bytes) |
| --- | ---: | ---: | ---: |
| Debug, -O0 | 76,444 | 100 | 39,756 |
| Release, -Os | 44,980 | 100 | 39,756 |

The text section shrank by 31,464 bytes (41.2%). The reported minimum free heap was 16,456 bytes during the Release run. Heap, static sections and per-task stack watermarks describe different resources and should be reported separately.

## Attitude estimation

Of 1,052 Release UART records, 101 preceded the first valid pair. The remaining 951 paired snapshots shared one epoch, with zero reported gaps after startup and zero ESKF errors. Magnetic observations were valid in 942 snapshots and corrections were reported in 939. These are counts of UART snapshots, not counts of all 100 Hz updates.

| Relative angle | RMSE (°) | 95th percentile absolute difference (°) | Maximum absolute difference (°) |
| --- | ---: | ---: | ---: |
| Roll | 0.1023 | 0.1220 | 0.4510 |
| Pitch | 0.4490 | 0.5640 | 0.7560 |
| Yaw | 1.1320 | 1.4240 | 2.0150 |

Yaw showed the greatest disagreement. Both filters saw the same suspended IMU. Without a calibrated reference, these values cannot identify which estimate was closer to the true orientation. The six-axis Jetson capture omits magnetic measurements, so it cannot reproduce all nine-axis corrections.
