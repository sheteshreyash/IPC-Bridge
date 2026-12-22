# IPC contract and Linux integration

Status: proposed semantics for Sprint 5 real-sensor mode; review against Sprint 3 producer and reader before implementation. Wire layout is frozen by `shared/telem0_protocol.h`.

## Legacy 36-byte format

| Offset | Type | Field | Sprint 5 real-mode meaning |
| ---: | --- | --- | --- |
| 0 | uint32 | magic | 0x54454C4D |
| 4 | uint32 | seq | transmission attempt counter, modulo 2^32; increment when armed, even if later timeout |
| 8 | uint32 | ts_us | low 32 bits of acquisition timestamp in microseconds since MCU boot |
| 12 | int32 | ax | specific force, milli-g |
| 16 | int32 | ay | specific force, milli-g |
| 20 | int32 | az | specific force, milli-g |
| 24 | int32 | gx | bias-corrected angular velocity, millidegrees/s |
| 28 | int32 | gy | bias-corrected angular velocity, millidegrees/s |
| 32 | int32 | gz | bias-corrected angular velocity, millidegrees/s |

Proposed wire encoding: little-endian fields, signed two's complement. SPI shifts each byte MSB first; that is independent of multi-byte ordering. First magic bytes are 4D 4C 45 54. Confirm actual Sprint 3 encoding before accepting this contract. Preserve size, offsets and magic; add compile-time assertions and golden fixtures. Units are a semantic contract, not guaranteed by the existing binary ABI. Userspace must explicitly select real or dummy source; the legacy packet cannot distinguish them. Do not change existing historical captures. Use round-to-nearest with defined ties, check finite and range before conversion, reject clipped/invalid data rather than passing fake zeros. Accel is not gravity-removed; gyro is not angular displacement. Axes follow right-handed MPU sensor frame, not drone/body remapping. Mag is aligned only for internal estimation. Uncalibrated accel must be labeled as such in session metadata.

`ts_us` wraps after ~71 min 35 s. Compute deltas by unsigned subtraction when continuous; detect resets/discontinuities separately (session markers outside legacy packet). Seq measures armed transfers, not all sensor samples; record sensor acquisition/drop counters separately. Repeated/stale samples suppressed; do not encode flags by stealing bits. Magic is not a CRC; corruption detection is limited. New protocol version must add integrity and validity fields explicitly.

## Example fixture (not recorded hardware)

magic=0x54454C4D, seq=1, ts_us=10000, ax=0, ay=0, az=-1000, gx=-250, gy=0, gz=500.

```text
4d 4c 45 54 01 00 00 00 10 27 00 00
00 00 00 00 00 00 00 00 18 fc ff ff
06 ff ff ff 00 00 00 00 f4 01 00 00
```

## Transfer state machine

IDLE (ready low) → PREPARE (copy immutable packet into dedicated TX buffer) → ARMED (SPI slave ready to accept all 36 clocks-worth of bytes) → SIGNAL (ready rising edge) → TRANSFER → COMPLETE/ERROR → IDLE. Arm before asserting ready. Keep ready asserted until completion or timeout, deassert between packets. Establish measured timeout and minimum low time; do not assert a new edge while a transfer is outstanding. Timeout must abort/reinitialize SPI safely and reject partial transfers; ensure late master requests cannot be mistaken for a new valid packet. Verify host recovery/resynchronization before resuming stream. Use full-duplex receive buffer for dummy master bytes. Start with interrupt or bounded dedicated task approach; if DMA later, audit DMA-accessible memory, alignment, cache coherency and IRQ priorities for H7.

## Linux path audit

Existing driver uses rising-edge GPIO IRQ, deferred SPI transfer, magic check, byte FIFO and misc character device. Existing reader polls and reads one packet. The baseline driver has potential hazards to audit: work scheduling may coalesce IRQs; SPI buffers are stack-based (review DMA suitability); actual transfer length is not verified; FIFO/drop counts and O_NONBLOCK behavior need review; removal must quiesce IRQ/work and protect open handles before freeing state. Treat these as review findings, not confirmed failures. Use counters for IRQs, work requests/coalescing, SPI errors/short frames, bad magic, FIFO drops, user packets and sequence gaps. FIFO capacity must be measured/documented (byte kfifo may round allocation). Retain `poll()`/read ABI. Avoid returning arbitrary binary as text for invalid frames. Rate-limit logs. Verify Linux 4.9 APIs against installed Jetson kernel.

## Extension strategy

First deliver actual six-axis data through `/dev/telem0`. Later define separately negotiated/versioned format (or separate endpoint) for mag, quaternion, RPY, status, timestamps and CRC. A new consumer and transport agreement are required before changing transfer length. Initial live attitude plots may use existing UART; Linux-based attitude output is a distinct M5 milestone. Never silently replace the legacy packet.
