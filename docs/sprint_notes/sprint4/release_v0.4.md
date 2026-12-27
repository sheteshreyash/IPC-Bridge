# v0.4-sprint4 — Bare-metal IMU integration

Release candidate notes; publish after clean build, flash verification and merge into main.

## Highlights

- Standalone NUCLEO-H753ZI CubeIDE project with MPU9250 SPI3 driver and AK8963 auxiliary I2C acquisition.
- Nominal 100 Hz sampling, gyro startup bias correction and Mahony-style relative attitude output.
- UART diagnostics, Live Expressions and SWV-ready global variables.
- Sprint 3 firmware and 36-byte Linux IPC ABI preserved without changes.

## Evidence and limitations

See [bare-metal validation](../../testing/baremetal_imu_validation.md). Full accelerometer calibration is disabled; magnetic factory adjustment is not hard-/soft-iron calibration. Absolute heading, dynamic angle accuracy, long-run endurance and SWV graph remain unverified. Relative attitude refers to the suspended sensor, not the Nucleo. No error-state EKF or real sensor Jetson integration in this release.

## Release procedure

Clean/build and flash the assembled project, verify UART and Live Expressions, review staged changes, merge the feature branch into main, then create and push annotated tag `v0.4-sprint4`. Do not tag until acceptance is complete.

Next: [Sprint 5](../sprint5/sprint5.md).
