# Sprint 5 — Real-time IMU telemetry

**RC1 is under bench test.** The target release is `v0.5-sprint5` on the verified main commit. Development branch `feature/sprint5-realtime-integration` builds on `v0.4-sprint4` (`d16bbef6773e9b9857561fcd316f3823f331ada9`).

## Start here

See the [system block diagram, sample flowchart, SPI sequence and timing diagrams](diagrams.md).

The STM32 reads a single IMU and sends two outputs. The Jetson receives six motion channels over SPI at about 100 Hz. The laptop receives lower-rate attitude and health reports over USB. A live plot alone cannot confirm that Linux receives packets.

1. Check the [board connections and CS1 device tree](hardware_setup.md). Earlier milestones used CS0.
2. Follow [M6](m6_implementation.md) to build Release, record both streams and verify the results.
3. Use the [validation plan](validation_plan.md) and [release checklist](ci_release.md) to identify outstanding work. This is a bench prototype with no flight qualification.

## How the implementation evolved

| Milestone | What it added |
| --- | --- |
| [M1](m1_implementation.md) | FreeRTOS tasks, acquisition and gyro calibration |
| [M2](m2_implementation.md) | Known dummy packets to test the SPI handshake |
| [M3](m3_implementation.md) | Real acceleration and angular rate in the original 36-byte format |
| [M4](m4_implementation.md) | Mahony and error-state Kalman estimates from shared samples |
| [M5](m5_implementation.md) | Live plots, UART recording and offline replay |
| [M6](m6_implementation.md) | CS1 integration, profiling, recovery tests and measured results |

## Release status

The [CS1 endurance results](bench_results.md) record both passing long runs and the six missing packets in the separate T09 attempt.

The [draft release notes](release_v0.5.md) summarize the tested builds, deployment requirements and open checks.

## Reference material

See the [architecture](architecture.md), [task timing](rtos_timing.md), [packet layout](ipc_contract.md) and [estimator design](estimator_design.md). The [requirements](requirements.md) define the intended scope. The [baseline audit](baseline_audit.md) records the starting point.
