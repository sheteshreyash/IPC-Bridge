# RTOS scheduling, data ownership and timing

Status: design proposal. Retain CMSIS-RTOS V2 API over FreeRTOS unless baseline audit shows a reason to change.

| Task | Relative priority | Activation | Initial stack bytes (measure) |
| --- | --- | --- | ---: |
| SensorTask | High | data-ready polling with bounded sleep, nominal 100 Hz | 2048 |
| AttitudeTask | AboveNormal | ordered sample queue | 4096 |
| TelemetryTask | AboveNormal | latest sample and transfer completion | 2048 |
| DebugTask | Low | 5–10 Hz | 2048 |
| LedTask | Low | 1–2 Hz | 512 |

These stack budgets are hypotheses; measure high-water marks in correct units. Check heap, interrupt priorities, FPU context, HAL timebase and RTOS tick. Verify generated RTOS initialization occurs; the Sprint 4 blocking call must not remain before scheduler start.

## Acquisition

- Keep SPI3 exclusively in SensorTask. Poll INT_STATUS with a bounded delay (initially 1 ms if tick supports it) and read only fresh data; avoid a 10 ms blind schedule that aliases sensor ODR. Use real acquisition timestamps for dt.
- Maintain a monotonic 64-bit microsecond timebase; verify timer clock and wrap handling. Timestamp at observed data-ready/read boundary and document measurement offset. Timestamp after register read is not a hardware sample clock. Never use UART print cadence as sample time.
- Existing 20 ms SPI timeout exceeds 10 ms nominal period. Establish shorter bounded normal-path budgets after measurement; record and recover from timeouts rather than silently missing deadlines.
- Startup calibration proceeds in bounded steps or a task state machine, not a busy-wait in main; keep diagnostics responsive.

## Exchange and loss policy

Use an ordered queue of 8 samples (initial) for estimator; on full, drop new sample and increment counter. Estimator detects discontinuities; skip/reinitialize as appropriate for large dt. No stale samples replayed as fresh. Telemetry uses a separate depth-one overwrite mailbox, publishing latest valid sample; count overwritten/unpublished samples and age. Keep queue elements by value. Use appropriate ISR-safe API and legal interrupt priorities for completion notifications.

## Timing budget (proposed, not measured)

| Item | Target |
| --- | --- |
| Sensor period | 10 ms nominal |
| Sensor read + conversion | p99 <= 2 ms |
| Mahony update | p99 <= 1 ms |
| ESKF update | p99 <= 3 ms, measure before optimizing |
| SPI wire time at 500 kHz, 36 bytes | 576 µs theoretical, excludes software/CS overhead |
| Acquisition-to-publish preparation | p99 <= 5 ms |
| Initial transport | 50 Hz, then 100 Hz if stable |

Do not sum independent percentile values as an end-to-end bound. Measure each stage and actual latency. If host falls behind, retain only newest eligible sample for next packet; never overwrite armed SPI buffer. Record queue high-water, sample gaps, overrun, timeouts, per-task CPU and deadline misses. Use DWT cycle counter for execution timing with wrap-safe subtraction and verified frequency, or a timer if DWT not available. Keep SWV optional; UART logging must be bounded and noncritical.
