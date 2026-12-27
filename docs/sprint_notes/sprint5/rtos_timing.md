# RTOS scheduling, data ownership and timing

The RC1 firmware uses CMSIS-RTOS V2 with FreeRTOS. The tick rate is 1 kHz. The table lists bytes allocated in `main.c` and minimum free **32-bit words** reported in the Release run.

| Task | Priority | Activation | Stack bytes | Free words |
| --- | --- | --- | ---: | ---: |
| Sensor | High | Poll for fresh data at about 100 Hz | 4096 | 825 |
| Attitude | AboveNormal | Ordered queue | 4096 | 843 |
| IPC | Normal | Latest sample and SPI completion | 2048 | 459 |
| Debug | Low | 200 ms delay, then 1,000 ms | 3072 | 311 |
| LED | Low | 500 ms delay | 1024 | 225 |

## Acquisition

SensorTask owns SPI3. It polls for fresh data, reads the sensor and applies calibration. The timestamp uses the MCU millisecond tick. Converting it to microseconds for SPI preserves millisecond resolution. Compute packet deltas modulo 2³². Use [M6](m6_implementation.md) for observed timing and separate timestamp rollover testing.

## Exchange and loss policy

Use an ordered queue of 8 samples for estimator; on full, drop new sample and increment counter. Estimator detects discontinuities; skip/reinitialize as appropriate for large dt. No stale samples replayed as fresh. Telemetry uses a separate depth-one overwrite mailbox, publishing latest valid sample; count overwritten/unpublished samples and age. Keep queue elements by value. Use appropriate ISR-safe API and legal interrupt priorities for completion notifications.

## Timing budget (proposed, not measured)

| Item | Target |
| --- | --- |
| Sensor period | 10 ms nominal |
| Sensor read + conversion | p99 <= 2 ms |
| Mahony update | p99 <= 1 ms |
| ESKF update | p99 <= 3 ms, measure before optimizing |
| SPI wire time at 1 MHz, 36 bytes | 288 µs theoretical, excludes software/CS overhead |
| Acquisition-to-publish preparation | p99 <= 5 ms |
| RC1 transport | 100 Hz nominal |

Do not sum independent percentile values as an end-to-end bound. Measure each stage and actual latency. If host falls behind, retain only newest eligible sample for next packet; never overwrite armed SPI buffer. Record queue high-water, sample gaps, overrun, timeouts, per-task CPU and deadline misses. Use DWT cycle counter for execution timing with wrap-safe subtraction and verified frequency, or a timer if DWT not available. Keep SWV optional; UART logging must be bounded and noncritical.
