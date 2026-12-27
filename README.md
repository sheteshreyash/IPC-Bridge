# IPC Bridge — real-time IMU telemetry from STM32 to Linux

IPC Bridge streams real accelerometer and gyroscope samples from a NUCLEO-H753ZI to a Jetson Nano at about 100 Hz. A laptop can plot relative attitude from the same IMU over USB.

Start with the [Sprint 5 guide](docs/sprint_notes/sprint5/sprint5.md), check the [CS1 wiring](docs/sprint_notes/sprint5/hardware_setup.md), then follow the [M6 bench procedure](docs/sprint_notes/sprint5/m6_implementation.md).

## Sprint 5 bench results

The STM32 runs acquisition, attitude estimation and SPI service in separate FreeRTOS tasks. An ordered queue preserves the sample history for fusion. A one-sample mailbox keeps the next transmission fresh when Linux falls behind. The [diagrams](docs/sprint_notes/sprint5/diagrams.md) show both paths.

| Capture | Consecutive packets read on Jetson | MCU rate | UART cross-check |
| --- | ---: | ---: | --- |
| Debug, 640.204 s | 64,000 | 99.967 Hz | All six axes matched at 126 shared timestamps and sequence numbers |
| Release, 120.053 s | 12,000 | 99.948 Hz | All six axes matched at 23 shared timestamps and sequence numbers |

The Release build recorded 49.90% and 60.35% CPU idle at the two diagnostic delays. A separate three-second reader pause caused a 187-packet gap. The reader then recovered for 1,000 consecutive intervals. See [release status and limits](docs/sprint_notes/sprint5/release_v0.5.md).

Run `sh tools/sprint5/verify.sh` from the repository root with a C compiler, Python 3 and a POSIX shell. These host tests use fixtures and require no hardware.

## Development milestones

| Sprint | Scope | Status |
| --- | --- | --- |
| 1 | Deterministic dummy telemetry over UART | Complete |
| 2 | FreeRTOS dummy telemetry | Complete |
| 3 | SPI + DATA_READY, Linux kernel driver, kfifo and `/dev/telem0` using dummy telemetry | Complete (Sprint 3 baseline) |
| 4 | Standalone MPU9250/AK8963 acquisition, gyro calibration, relative quaternion attitude | Standalone bench baseline |
| 5 | FreeRTOS real sensor pipeline, SPI1 IPC, Jetson integration, error-state EKF and system profiling | RC1 bench testing in progress |

## Hardware and tools

- NUCLEO-H753ZI (Sprint 4 and 5 target; earlier notes may name H743ZI)
- GY-9250 MPU9250/AK8963 breakout
- NVIDIA Jetson Nano Developer Kit P3450 4GB (Sprint 5 uses CS1 on physical pin 26)
- Windows 11, Ubuntu 22.04 LTS, STM32CubeIDE
- Sprint 3 Jetson baseline: L4T R32.7.6, Ubuntu 18.04.6 LTS, Linux 4.9.337-tegra, AArch64 (as recorded in prior release notes)

## Sprint 4 standalone data path

```text
MPU9250 + AK8963 -> SPI3 -> STM32H753ZI
    -> calibration -> Mahony-style quaternion estimator
    -> relative roll / pitch / yaw -> USART3 / Live Expressions
```

Import [`sprint4-baremetal-2`](firmware/stm32/cubeide_projects/sprint4-baremetal-2) as an existing CubeIDE project. The project is standalone: SPI1 configuration is retained, but the blocking application does not start FreeRTOS or transmit real sensor packets to the Jetson.

## Sprint 3 preserved data path

```text
STM32 FreeRTOS dummy telemetry -> 36-byte packet -> SPI1 slave
    -> DATA_READY -> Jetson IRQ -> workqueue -> SPI master
    -> packet validation -> kfifo -> /dev/telem0 -> telemetry_reader
```

The previous firmware, kernel driver, shared packet ABI and reader remain unchanged.

## Documentation

- [Sprint 4 summary](docs/sprint_notes/sprint4/sprint4.md)
- [Sprint 4 release notes](docs/sprint_notes/sprint4/release_v0.4.md)
- [Sprint 4 hardware setup](docs/setup/hardware_setup.md)
- [Bare-metal validation](docs/testing/baremetal_imu_validation.md)
- [Sprint 5 acceptance criteria](docs/sprint_notes/sprint5/validation_plan.md)

Full accelerometer and magnetic calibration, independent attitude accuracy and extended endurance remain open. Live visualization uses UART. This prototype has no flight qualification.
