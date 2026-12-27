# Acceptance review · T01–T16

[Final report](sprint6.md) · [Original targets](../sprint5/validation_plan.md) · [Results](results.md)

The verdict describes the evidence available for this review. A partial result leaves at least one original criterion unverified. No target has been relaxed to obtain a pass.

| ID | Assessment | Evidence and remaining boundary |
| --- | --- | --- |
| T01 · Baseline | Partial | Tagged export and host suite checked. Clean builds of both historical targets were outside this review. |
| T02 · RTOS | Partial | Sustained reader rates near 100 Hz. Fresh acquisition counts and scheduling throughout each long run need aligned logs. |
| T03 · Calibration | Partial | Startup suppression, rejection counts and successful initialization observed. Controlled timeout coverage remains open. |
| T04 · Sample timing | Partial | Reader p99 met the 2 ms target. Source intervals require separate accounting. |
| T05 · Queue pressure | Open | The Linux FIFO test does not exercise the STM32 ordered queue under deliberate consumer delay. |
| T06 · Packet ABI | Host checks passed | 36-byte fixture, signed values and wrap cases exercised. See [contract](../sprint5/ipc_contract.md). |
| T07 · Dummy transport | Partial | 1,000-frame fixture passed. The illustrative waveform cannot substitute for an instrument trace. |
| T08 · Real transport | Matched subset passed | 126 Debug and 23 Release overlaps matched all six channels. Remaining frames had no paired UART observation. |
| T09 · Delivery | Failed attempt, unresolved | Six IDs missing in one run. No aligned denominator establishes the 99.9% armed-to-reader target. |
| T10 · Host absence | Partial | 2,000 consecutive frames after restart. Recovery within a single MCU boot remains unverified. |
| T11 · FIFO and IRQ | Partial | Deliberate pause, 187 losses and recovery observed. IRQ coalescing and unexpected boot remain unresolved. |
| T12 · Estimator replay | Partial | Synthetic tests passed. Full magnetic replay and independent drift characterization remain open. |
| T13 · Accuracy | Unverified | Suspended sensor without a calibrated angle reference. Agreement is a consistency metric. |
| T14 · Visualization | Demonstrated | Live relative angles and CSV recording observed. Earlier GUI shutdown errors remain relevant to interactive use. |
| T15 · Endurance | Reader checks passed | Both duration targets and rollover observed. Complete health and reset accounting across the same intervals remain open. |
| T16 · Reproducibility | Partial | Host tests passed on the export. A fresh cross-build and board-specific CS1 deployment were not repeated. |

## Scope decision

Close the documentation work as a bench evaluation. Keep T09 visible in the release notes. Do not infer a delivery guarantee, absolute heading accuracy, safe independent power sequencing or field readiness from these observations. Future hardware work should start with the [qualification procedure](../sprint5/qualification.md).
