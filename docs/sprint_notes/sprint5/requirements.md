# Sprint 5 requirements and milestones

Status: planned. Numbers below are initial engineering acceptance targets, not measured results or guarantees. Review after baseline measurements before changing targets.

| ID | Requirement | Acceptance evidence |
| --- | --- | --- |
| S5-R01 | Reproduce Sprint 4 on a clean project and Sprint 3 IPC on the target | Build logs, flash identity, UART and known packet capture |
| S5-R02 | Scheduled acquisition with sensor ownership confined to one task | 100 Hz nominal, fresh samples, no silent queue drops |
| S5-R03 | Startup bias estimation and explicit sensor quality state | Calibrated gyro; invalid startup not published; accel/mag calibration status reported |
| S5-R04 | Preserve Mahony baseline and measured dt | Host replay and stationary/dynamic bench logs |
| S5-R05 | Preserve 36-byte ABI and deliver measured accel/gyro | Golden byte fixture, matching STM32 and Jetson captures |
| S5-R06 | Reliable SPI1/IRQ/kfifo/userspace integration | Sequence accounting, transport errors, timeout and restart tests |
| S5-R07 | Implement attitude-only ESKF with online gyro-bias state | Math tests, covariance checks and matched replay comparison |
| S5-R08 | Add separately versioned attitude/magnetic diagnostics and visualization | Compatibility tests, live plots, recorded data |
| S5-R09 | Improve calibration and quantify accuracy | Rigid fixture tests; if mounting prevents calibration, explicitly qualify scope before release |
| S5-R10 | Measure real-time and resource performance | Timing percentiles, CPU/stack/queue usage and endurance logs |
| S5-R11 | Reproduce build and release environment | Clean builds, versioned artifacts and CI records |

## Milestones and gates

| Milestone | Scope | Exit gate |
| --- | --- | --- |
| M0 | Documentation and baseline | Review design, inventory exact source and hardware |
| M1 | RTOS sensor pipeline | Scheduler running; calibrated data + Mahony UART at target rate |
| M2 | Restore dummy IPC | Golden packet received at Jetson, recovery tested |
| M3 | Real IMU IPC | Physical movement visible in `/dev/telem0`, units/timing verified |
| M4 | Estimator and calibration | ESKF tests and measured Mahony comparison, explicit accuracy limitations |
| M5 | Extended output and plotting | Versioned stream and live graphs; legacy ABI remains intact |
| M6 | Endurance, CI and release | All applicable gates recorded; tag and GitHub release |

Non-goals: full navigation, position estimation, ArduPilot integration, flight-control qualification, GPU acceleration for its own sake, redesigning the existing ABI to carry Euler angles. No optimization before profiling. DMA is conditional on measurement; hardware interrupt for IMU is optional. Avoid changing the proven CPU clock and sensor bus during initial integration.
