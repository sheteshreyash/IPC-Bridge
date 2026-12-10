# Sprint 5 Packet Format

**Status: planned for Sprint 5.** Sprint 4 is standalone bare-metal firmware; the existing Sprint 3 dummy telemetry ABI and transport remain unchanged. This document is a design/test plan, not evidence of real sensor IPC validation.

## Current Packet Type

Sprint 5 continues to use the fixed-format telemetry packet established during Sprint 3.

The packet ABI is intentionally preserved while the data source changes from dummy telemetry to real MPU-9250 measurements.

---

## Current Structure

The shared packet contains:

```text
magic
seq
ts_us
ax
ay
az
gx
gy
gz
```

Reference: `shared/telem0_protocol.h` defines the packed 36-byte ABI (9 × 32-bit fields). Real sensor units and timestamp semantics must be agreed before integration; magnetometer and attitude are not part of this packet.
