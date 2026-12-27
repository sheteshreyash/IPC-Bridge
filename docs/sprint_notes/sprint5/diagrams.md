# Sprint 5 diagrams

The Sprint 5 diagrams show the complete sensor-to-Laptop and sensor-to-Jetson
data paths, the CS1 transfer sequence, and the timing relationships used by the
release measurements.

## System overview

The [Sprint 5 system block diagram](../../diagrams/block_diagrams/sprint5_system_overview.mmd)
shows the STM32 acquisition and fusion tasks, the Jetson telemetry reader, and
the Laptop USB diagnostics path.

```mermaid
flowchart TD
    I["MPU9250 and AK8963"]
    subgraph Board["NUCLEO-H753ZI · FreeRTOS"]
        S["Sensor task · 100 Hz target"]
        A["Attitude task · Mahony and ESKF"]
        P["IPC task · SPI1 slave"]
        D["Debug task · USART3"]
        S -->|8 ordered samples| A
        S -->|Latest eligible sample| P
        S -->|Sensor status| D
        A -->|Paired estimates| D
        P -.->|Transfer counters| D
    end
    I -->|SPI3 · STM32 master| S
    P -->|PB1 READY and PA6 MISO| J["Jetson Nano · spi0.1 master"]
    J -->|CS1 pin 26 and clock pin 23| P
    J -->|Linux FIFO| U["/dev/telem0 · six motion channels"]
    D -->|ST-LINK USB| L["Laptop · attitude and health logs"]
```

## Data flow

The [Sprint 5 data flowchart](../../diagrams/flowcharts/sprint5_data_flow.mmd)
covers ordered fusion samples, the latest-sample IPC queue, SPI packets, and
USB attitude snapshots.

```mermaid
flowchart TD
    S["Read IMU and apply gyro bias"] --> Q{"Room in ordered queue?"}
    Q -->|Yes| A["Queue for attitude estimation"]
    Q -->|No| F["Count QDROP"]
    A --> C{"Unclipped and convertible?"}
    F --> C
    C -->|No| R["Count REJ"]
    C -->|Yes| M["Overwrite latest IPC sample"]
    M --> T["IPC task takes newest sample and counts skipped source IDs"]
    T --> E{"Age at most 20 ms?"}
    E -->|No| X["Count STALE"]
    E -->|Yes| N{"PA4 NSS high?"}
    N -->|No| B["Count NSS_LOW"]
    N -->|Yes| H["Arm SPI1 and check TX preload and NSS"]
    H -->|Failed| Z["Count ERR and recover SPI1"]
    H -->|Ready| V["Raise PB1 and wait for completion"]
    V -->|Success| Y["Count DONE and update S5_TX"]
    V -->|Error| Z
    V -->|50 ms timeout| W["Count TO and recover SPI1"]
```

## CS1 SPI sequence

The [CS1 SPI sequence diagram](../../diagrams/sequence_diagrams/sprint5_cs1_sequence.mmd)
documents the READY handshake and each side of the SPI transfer.

```mermaid
sequenceDiagram
    participant M as STM32 IPC
    participant J as Jetson IRQ and worker
    participant F as Kernel FIFO
    participant U as Jetson reader
    M->>M: Arm SPI1 and preload TX
    M->>J: PB1 rises on GPIO 200
    J->>J: Schedule worker and call spi_sync
    J->>M: Assert CS1 and supply 288 clocks
    M-->>J: Shift 36 bytes on MISO during those clocks
    par STM32 completion
        M->>M: Callback lowers READY and wakes IPC
        M->>M: Check transfer counts and record DONE
    and Linux completion
        J->>J: Check return code and magic
        alt Valid packet and FIFO space
            J->>F: Enqueue complete packet
            J-->>U: Wake waiting reader
            U->>F: Read /dev/telem0
            F-->>U: Return one packet
        else FIFO full
            J->>J: Drop incoming packet and warn
        else SPI error or bad magic
            J->>J: Log failure and discard
        end
    end
```

## Timing

The [Sprint 5 timing model](../../diagrams/timing_diagrams/sprint5_timing.mmd)
shows acquisition, queueing, SPI, and Linux receive timing. The
[Signal timing diagram](../../diagrams/timing_diagrams/sprint5_signals.svg)
illustrates READY and SPI timing. The waveform is schematic. No logic analyzer capture is implied.

```mermaid
sequenceDiagram
    participant S as Sensor
    participant M as IPC task
    participant J as Jetson
    S->>M: Publish latest eligible sample
    M->>J: Raise READY after arming SPI1
    alt Host clocks a complete packet in time
        J->>M: CS1 low for transaction
        Note over M,J: 288 clocks at 1 MHz take 288 microseconds
        M-->>J: READY falls on completion callback
        M->>M: Record DONE after validation
    else No completion notification within 50 ms
        M->>M: Count TO and lower READY
        M->>M: Reset SPI1 and reinitialize
        Note over S,M: Sensor can overwrite latest during recovery
        M->>M: Count RST and delay 100 ms after recovery
    end
    M->>M: Delay 2 ms before checking mailbox again
```

![Illustrative READY, NSS and SCK timing](../../diagrams/timing_diagrams/sprint5_signals.svg)
