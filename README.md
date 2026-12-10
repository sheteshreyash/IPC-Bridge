# IPC Bridge Project

A modular embedded Linux IPC project using STM32 and NVIDIA Jetson Nano, with a standalone nine-axis sensor-processing firmware introduced in Sprint 4.

## Development milestones

| Sprint | Scope | Status |
| --- | --- | --- |
| 1 | Deterministic dummy telemetry over UART | Complete |
| 2 | FreeRTOS dummy telemetry | Complete |
| 3 | SPI + DATA_READY, Linux kernel driver, kfifo and `/dev/telem0` using dummy telemetry | Complete (Sprint 3 baseline) |
| 4 | Standalone MPU9250/AK8963 acquisition, gyro calibration, relative quaternion attitude | Functional bench milestone; release build/check pending |
| 5 | FreeRTOS real sensor pipeline, SPI1 IPC, Jetson integration, error-state EKF and system profiling | Planned |

## Hardware and tools

- NUCLEO-H753ZI (Sprint 4 target; earlier notes may name H743ZI)
- GY-9250 MPU9250/AK8963 breakout
- NVIDIA Jetson Nano Developer Kit P3450 4GB (Sprint 3 baseline; real sensor integration planned for Sprint 5)
- Windows 11, Ubuntu 22.04 LTS, STM32CubeIDE
- Sprint 3 Jetson baseline: L4T R32.7.6, Ubuntu 18.04.6 LTS, Linux 4.9.337-tegra, AArch64 (as recorded in prior release notes)

## Sprint 4 current data path

```text
MPU9250 + AK8963 -> SPI3 -> STM32H753ZI
    -> calibration -> Mahony-style quaternion estimator
    -> relative roll / pitch / yaw -> USART3 / Live Expressions
```

Import [`sprint4-baremetal`](firmware/stm32/cubeide_projects/sprint4-baremetal) as an existing CubeIDE project. The project is standalone: SPI1 configuration is retained, but the blocking application does not start FreeRTOS or transmit real sensor packets to the Jetson.

## Sprint 3 preserved data path

```text
STM32 FreeRTOS dummy telemetry -> 36-byte packet -> SPI1 slave
    -> DATA_READY -> Jetson IRQ -> workqueue -> SPI master
    -> packet validation -> kfifo -> /dev/telem0 -> telemetry_reader
```

The previous firmware, kernel driver, shared packet ABI and reader remain unchanged.

## Documentation

- [Sprint 4 summary](docs/sprint_notes/sprint4.md)
- [Sprint 4 release notes](docs/sprint_notes/release_v0.4.md)
- [Hardware setup](docs/setup/hardware_setup.md)
- [Bare-metal validation](docs/testing/baremetal_imu_validation.md)
- [Sprint 5 plan](docs/sprint_notes/sprint5.md)

Full accelerometer and magnetic calibration, quantitative attitude accuracy, extended endurance and SWV graph validation remain open. This is a bench-development milestone, not flight-ready firmware.
