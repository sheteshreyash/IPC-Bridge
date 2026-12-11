# Verification, performance and endurance plan

Status: test plan only. All results pending. Targets are provisional; changes require a recorded decision with evidence. Record commit hash, board, toolchain, clock, firmware config, calibration, sample count, timestamp source, test conditions and pass/fail for each run.

| Test | Method | Initial acceptance target |
| --- | --- | --- |
| T01 baseline | Clean builds of both prior projects and bench replay | Reproducible or documented missing dependencies resolved |
| T02 RTOS | Task counters, timing, LED; stationary and motion | 95–105 fresh samples/s over 60 s; no deadlock |
| T03 calibration | Stationary, deliberate motion, timeout | Bias successful when stationary; invalid startup suppressed |
| T04 sample timing | Record MCU acquisition intervals | nominal 10 ms; p99 absolute jitter <= 2 ms on healthy intervals, count all gaps |
| T05 queue pressure | Delay consumer deliberately | counted loss, bounded memory, recovery |
| T06 ABI | Golden fixture and compiler layout checks | 36 bytes, offsets and signed decoding exact |
| T07 dummy IPC | known packets and scope traces | no mismatches in 1000 healthy transfers |
| T08 real IPC | compare MCU and Jetson values by seq; rotate IMU | exact integers for matched packets, expected signs and units |
| T09 transport quality | 10 min steady 100 Hz stream | >= 99.9% of armed packets delivered; zero unexplained duplicates/bad magic; all loss classified |
| T10 host absence | boot MCU first, stop reader, disconnect/reconnect safely | no sensor stall, bounded timeout and successful recovery |
| T11 FIFO/IRQ | slow consumer, stress workqueue, count IRQs | observable drops/coalescing, no crash or silent corruption |
| T12 estimator replay | synthetic truth and matched captured input | finite normalized q, PSD covariance, recorded RMSE and drift |
| T13 static/dynamic accuracy | nonmagnetic rigid fixture, known angles | initial roll/pitch error <= 2° static after calibration; yaw accuracy target only after verified magnetic calibration; report dynamic error rather than assume |
| T14 visualization | UART or versioned Linux stream | live RPY with timestamps, missing sample markers, CSV capture |
| T15 endurance | >= 60 min nominal; separate >72 min wrap test | no deadlock/reset/stack overflow, report all drops and drift |
| T16 reproducibility | clean checkout, CI and target build | application compile/link plus host tests and documented deployment |

## Measurement method

Record sensor acquisition count, estimator accepted/rejected, queue drops, packet armed/completed/timeouts, IRQ count, SPI results, FIFO drops and userspace sequence. For nominal 100 Hz, ten minutes is ~60,000 samples, but use actual counters as denominator. Distinguish sensor loss from intentional downsampling. Report p50/p95/p99/max and sample count for each latency metric; use monotonic clocks. MCU timestamps and Jetson timestamps are different clock domains: one-way end-to-end latency needs a common hardware event/logic analyzer or explicit offset+drift synchronization with uncertainty. Without it, report MCU and host segments separately. Do not subtract raw timestamps across clocks.

Log FreeRTOS runtime statistics (validated timer), stack high-water and heap minimum, queue high-water, kernel and userspace CPU, SPI wire duration and IRQ-to-work/service timing. Document measurement overhead and compare logging on/off. CPU headroom target >= 30% idle under nominal workload, stack margin >=25% of each allocation, no unaccounted loss. These are initial targets.

## Result template

| Run ID | Commit | Test | Observed result   | Evidence path/hash | PASS/FAIL/DEFERRED |
| ------ | ------ | ---- | ----------------- | ------------------ | ------------------ |
| TBD    | TBD    | Txx  | Not run           | TBD                | Pending            |

Save compact representative evidence and summary in repository; raw logs are currently ignored. Store large logs as release/CI artifacts or separate data with hash and metadata. Never label an unexecuted test as passed. Scope changes require explicit signoff; no flight-readiness claim.
