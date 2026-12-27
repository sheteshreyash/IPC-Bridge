# Sprint 4 — Bare-metal IMU integration and attitude estimation

## Goal

Validate physical sensor acquisition and relative attitude on the STM32 independently of the previously demonstrated dummy-data Linux IPC pipeline. Integration of real samples into that pipeline is moved to Sprint 5.

## Delivered

1. SPI3 master and manual chip-select for the MPU9250; identity and configuration readback.
2. Data-ready-polled 14-byte accelerometer/temperature/gyroscope burst reads at nominal 100 Hz.
3. Stationary 500-sample gyroscope bias calibration and guided six-face accelerometer calibration implementation (disabled on the suspended mount).
4. AK8963 internal auxiliary I2C master driver; factory sensitivity adjustment, little-endian decoding, axis alignment and data validity counters.
5. Gyro range increased to ±500 degrees/s, with matching sensitivity and readback.
6. Mahony-style quaternion observer, measured integration interval, local magnetic reference, disturbance gates and relative zero reference.
7. UART diagnostics and CubeIDE Live Expressions; SWV variables exposed but timeline not verified.

## Acceptance

Observed HTerm logs showed functional stationary/dynamic sensor acquisition, gyro calibration, magnetic samples and stationary relative attitude. Live Expressions resolved the attitude variables. See [validation evidence](../../testing/baremetal_imu_validation.md). The assembled release project requires a clean CubeIDE build and flash before tagging.

## Deferred

Full accelerometer/magnetometer calibration, quantitative dynamic attitude accuracy, endurance and SWV graph troubleshooting. FreeRTOS scheduling, real sensor packet exchange, error-state EKF, Jetson testing and system profiling are Sprint 5 work. No real sensor IPC is claimed for Sprint 4.
