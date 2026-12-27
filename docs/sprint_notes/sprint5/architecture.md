# Sprint 5 architecture

The STM32 distributes each sample to two consumers. Fusion needs samples in order. SPI needs the freshest eligible sample when the master is ready.

```mermaid
flowchart TD
    IMU[MPU9250 and AK8963] -->|SPI3| S[Sensor task]
    S -->|Ordered queue of eight| A[Attitude task]
    S -->|Latest sample| T[IPC task]
    A -->|Paired estimates| D[Debug task]
    S -->|Sensor status| D
    D -->|USART3 via USB| L[Laptop plot and logs]
    T -->|READY and SPI1| K[Jetson CS1 driver]
    K -->|FIFO| U[Jetson telemetry reader]
```

## Source map

The [CubeIDE project](../../../firmware/stm32/cubeide_projects/sprint5-realtime-integration/) contains the following files under `Core/Src/`.

| File | Responsibility |
| --- | --- |
| `main.c` | Peripheral setup, thread creation and scheduler startup |
| `sprint5_app.c` | Acquisition, calibration, queues, diagnostics and profiling |
| `s5_attitude.c` | Sample continuity, initial reference and paired filter updates |
| `attitude_estimator.c` and `s5_eskf.c` | Mahony reference and error-state Kalman filter |
| `s5_ipc.c` | SPI1 transfer, READY signalling, timeout and recovery |

The [Linux driver](../../../kernel/telem0_driver.c) schedules an SPI read on a rising READY edge, checks the magic value and queues complete packets. The [reader](../../../tools/sprint5/check_real.py) checks sequence and timing. The [laptop tool](../../../tools/sprint5/attitude.py) decodes attitude snapshots.

## Startup and faults

`STATE` progresses through 0 (start), 1 (warmup), 2 (gyro calibration) and 3 (run). State 4 indicates IMU failure. Fusion needs its own quiet reference window after calibration. Check validity before interpreting angles. If the magnetometer is unavailable the firmware can continue with acceleration and gyro data. A slow SPI reader can lose packets even while fusion remains healthy.

See [task timing](rtos_timing.md), [wire format](ipc_contract.md) and [bench results](m6_implementation.md).
