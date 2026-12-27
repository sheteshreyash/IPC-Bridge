# System overview — Sprint 4 baseline

## Historical standalone implementation

```text
MPU9250 + AK8963 (auxiliary I2C inside MPU9250)
  -> SPI3 master -> NUCLEO-H753ZI
  -> raw sample -> gyro bias correction / magnetic factory adjustment
  -> Mahony-style quaternion observer -> relative roll, pitch, yaw
  -> USART3 diagnostics / CubeIDE Live Expressions
```

The application is bare-metal and blocking, before `osKernelInitialize()`. FreeRTOS and SPI1 are present in generated configuration but inactive as an IPC producer. No real sensor data reaches Jetson in Sprint 4.

## Preserved Sprint 3 system

```text
STM32 dummy telemetry -> SPI1 slave + DATA_READY -> Jetson IRQ
  -> workqueue -> SPI master -> packet validation -> kfifo
  -> /dev/telem0 -> telemetry_reader
```

Sprint 5 combines the two paths. See [Sprint 5 implementation](../sprint_notes/sprint5/sprint5.md).
