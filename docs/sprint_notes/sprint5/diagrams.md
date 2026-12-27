# Sprint 5 diagrams

The Sprint 5 diagrams show the complete sensor-to-Laptop and sensor-to-Jetson
data paths, the CS1 transfer sequence, and the timing relationships used by the
release measurements.

## System overview

The [Sprint 5 system block diagram](../../diagrams/block_diagrams/sprint5_system_overview.mmd)
shows the STM32 acquisition and fusion tasks, the Jetson telemetry reader, and
the Laptop USB diagnostics path.

## Data flow

The [Sprint 5 data flowchart](../../diagrams/flowcharts/sprint5_data_flow.mmd)
covers ordered fusion samples, the latest-sample IPC queue, SPI packets, and
USB attitude snapshots.

## CS1 SPI sequence

The [CS1 SPI sequence diagram](../../diagrams/sequence_diagrams/sprint5_cs1_sequence.mmd)
documents the READY handshake and each side of the SPI transfer.

## Timing

The [Sprint 5 timing model](../../diagrams/timing_diagrams/sprint5_timing.mmd)
shows acquisition, queueing, SPI, and Linux receive timing. The
[Signal timing diagram](../../diagrams/timing_diagrams/sprint5_signals.svg)
provides the measured READY and SPI signal view.
