# Sprint 5 — Real Telemetry End-to-End Validation

Original test plan. See the [M6 bench procedure and measured results](../sprint_notes/sprint5/m6_implementation.md) for the current CS1 setup.

## Objective

Verify that real MPU-9250 accelerometer and gyroscope measurements reach Jetson userspace through the existing Sprint 3 IPC architecture.

## Data Path

```text
MPU-9250
    ↓
STM32
    ↓
FreeRTOS
    ↓
Telemetry Packet
    ↓
SPI
    ↓
Jetson IRQ
    ↓
Kernel Driver
    ↓
kfifo
    ↓
/dev/telem0
    ↓
telemetry_reader
```
