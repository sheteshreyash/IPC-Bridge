# Sprint 4 data flow

1. Initialize HAL, clocks, GPIO, USART3, SPI1 and SPI3.
2. Enter the standalone blocking IMU application before RTOS startup.
3. Verify MPU9250 identity and register configuration; collect fresh stationary samples for gyro bias.
4. Initialize AK8963 over the MPU9250 auxiliary I2C master; retain six-axis fallback if unavailable.
5. Poll data-ready, read accel/gyro and magnetic shadow registers, convert and align measurements.
6. Establish initial attitude from gravity and a local magnetic reference when available.
7. Propagate and correct the quaternion using measured host polling interval and validity checks.
8. Publish relative attitude and diagnostic flags via UART and debugger globals.

The separate SPI1 / DATA_READY / Linux workqueue / kfifo / `/dev/telem0` pipeline remains a Sprint 3 dummy-data baseline. See the [integrated data paths](../sprint_notes/sprint6/design.md) for real packet publication.
