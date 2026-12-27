# Why the system has two data paths

[Final report](sprint6.md) · [Source map](../sprint5/architecture.md) · [Timing and sequence diagrams](../sprint5/diagrams.md)

## Follow one sample

1. The STM32 is SPI3 master. It reads acceleration and angular velocity from the MPU9250 and obtains AK8963 magnetic observations through the MPU's auxiliary bus. Startup estimates gyro bias before normal streaming.
2. The sensor task passes ordered samples to the attitude task. Its eight-entry queue absorbs short scheduling delays. A full queue increments `QDROP`. The telemetry task independently receives the latest eligible sample through a one-entry mailbox.
3. The attitude task updates Mahony and the error-state Kalman filter (ESKF). The UART reports relative roll, pitch and yaw, validity and reference epoch. The Jetson packet contains acceleration and bias-corrected angular velocity. Check `S5_IPC REAL` because the packet has no real/dummy flag.
4. The STM32 is SPI1 slave. It arms the transfer before raising PB1. The Jetson handles the rising edge on GPIO200, schedules work and clocks the packet using CS1. The worker checks the magic value and available FIFO space before waking a reader.

## What the filters estimate

Both estimators propagate orientation from angular rate. Gravity helps constrain tilt when specific force is a suitable gravity observation. Magnetic updates can constrain heading when the field is usable. The Mahony observer applies feedback to angular rate. The ESKF propagates a nominal quaternion and estimates small attitude and gyro-bias errors with a covariance matrix. See the [estimator design](../sprint5/estimator_design.md) and [ESKF source](../../../firmware/stm32/cubeide_projects/sprint5-realtime-integration/Core/Src/s5_eskf.c).

Relative angles depend on the starting reference. Compare only valid rows in the same epoch. A new reference can introduce a step even if physical motion is continuous. Shared inputs also allow both filters to agree while sharing a calibration error.

## Where can a packet disappear?

```mermaid
flowchart TD
    A["Fresh sample available"] --> B{"SPI armed?"}
    B -->|No| C["Inspect NSS_LOW, STALE and REJ"]
    B -->|Yes| D{"Transfer complete?"}
    D -->|No| E["Inspect TO, ERR and RST"]
    D -->|Yes| F{"Worker received valid magic?"}
    F -->|No| G["Inspect SPI errors and header"]
    F -->|Yes| H{"FIFO space?"}
    H -->|No| I["Driver drops incoming packet"]
    H -->|Yes| J["Reader checks sequence and time"]
```

The diagram is a diagnostic guide. MCU and Linux completion checks run independently. The [driver](../../../kernel/telem0_driver.c) schedules a shared work item, so IRQ totals alone cannot prove one read per edge. The magic word detects some framing errors but provides no payload checksum.

### The three-second pause

The [shared header](../../../shared/telem0_protocol.h) defines 36 bytes per packet. The driver requests 64 × 36 = 2,304 bytes for its byte FIFO. With [power-of-two allocation](https://www.kernel.org/doc/html/v4.20/core-api/kernel-api.html), 4,096 bytes hold 113 complete packets. At 100 Hz, about 300 packets arrive in three seconds. Starting from an empty FIFO, 300 − 113 = 187 potential drops. This matches the observed gap. The calculation assumes a steady stream and an initially empty queue. The capture did not directly measure allocated bytes.

That calculation explains why a warmup of 128 packets can drain old queued entries. A warmup also excludes data from the measured window, so retain it in the test record. See the [pressure test](../../../tools/sprint5/t11_reader.py).
