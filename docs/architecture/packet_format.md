# Telemetry packet

The [shared header](../../shared/telem0_protocol.h) defines a packed 36-byte record. See the [field table](../sprint_notes/sprint5/ipc_contract.md) for offsets, units and rollover rules.

Sprint 3 and Sprint 5 use the same layout. Confirm `S5_IPC REAL` on UART to identify measured data. The first three unsigned words hold the magic value, armed transfer number and acquisition time. Six signed words carry acceleration in mg and bias-corrected angular velocity in millidegrees per second. Magnetic observations and relative attitude travel separately over UART.
