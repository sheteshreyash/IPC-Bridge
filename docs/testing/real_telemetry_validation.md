# Sprint 5 — Real Telemetry End-to-End Validation

**Status: planned for Sprint 5.** Sprint 4 is standalone bare-metal firmware; the existing Sprint 3 dummy telemetry ABI and transport remain unchanged. This document is a design/test plan, not evidence of real sensor IPC validation.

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
