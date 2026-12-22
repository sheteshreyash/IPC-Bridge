# Baseline audit and design decisions

Status: initial targeted review; not a full source audit or build. Baseline tag `v0.4-sprint4`. The public tagged source and current documentation were inspected; exact local project ZIP, hardware and current toolchain have not been independently checked.

## Observations

| Source | Finding / action |
| --- | --- |
| Sprint 4 `Core/Src/main.c` | SPI1 slave and SPI3 master initialized; blocking IMU bring-up invoked before scheduler. Move runtime into tasks; check generated task and timer config. |
| Sprint 4 `Core/Inc/mpu9250.h` | Driver already exposes physical units and has 20 ms timeout. Preserve ranges initially; measure timeout/scheduling behavior. |
| Sprint 4 `Core/Inc/attitude_estimator.h` | Quaternion and local-world conventions exist. Keep them, add separate ESKF. |
| `shared/telem0_protocol.h` | Packed 36-byte layout; no units, version or CRC field. Define real-mode semantics without changing ABI. Audit kernel integer typedef portability. |
| `kernel/telem0_driver.c` | Existing IRQ/workqueue/SPI/FIFO implementation. Audit coalescing, DMA buffer suitability, lengths, read semantics and removal lifecycle. |
| `user/telemetry_reader/main.cpp` | Poll/read/print implementation; add explicit units, invalid-frame handling, logging and diagnostics. |
| `.gitignore` | Metadata exceptions target `sprint4-baremetal`, actual tagged folder `sprint4-baremetal-2`. Verify tracked configuration and repair in Sprint 5. |
| `docker/Dockerfile`, `.github/workflows/container.yml` | Host environment and main-triggered publication. Add actual target build and versioned image publishing. |

## Decision log (proposed unless user has already agreed)

| ID | Decision | State |
| --- | --- | --- |
| D01 | FreeRTOS, ESKF, real Jetson telemetry belong to Sprint 5 | Agreed in prior sprint closure |
| D02 | Preserve Sprint 1–4 history; new separate Sprint 5 CubeIDE project | Proposed |
| D03 | Integrate Mahony + real IPC before ESKF | Proposed |
| D04 | Legacy wire layout unchanged; real units milli-g and mdps; sensor frame | Proposed, verify previous semantics |
| D05 | Ordered estimator queue + independent latest-sample mailbox | Proposed |
| D06 | UART fallback for SWV; versioned extended Linux telemetry | Proposed |
| D07 | Clock unchanged initially; 50 Hz IPC bring-up, then 100 Hz | Proposed |
| D08 | Quantitative test criteria provisional until bench baseline | Proposed |

## Inputs required for implementation

Final local Sprint 4 CubeIDE ZIP (including project metadata), exact repository checkout and branch status, Sprint 3 source/build instructions, actual Jetson model/carrier and OS/kernel/pinmux information, confirmed wiring, current calibration capability and baseline test logs. Public repository URL is already known; do not require user to repeat it. Check local firmware against tag and reconcile manual edits before porting.

## Source references

- [Tagged repository](https://github.com/sheteshreyash/IPC-Bridge/tree/v0.4-sprint4)
- [Existing Sprint 5 roadmap at main](https://github.com/sheteshreyash/IPC-Bridge/blob/main/docs/sprint_notes/sprint5.md)
- [Shared header](https://github.com/sheteshreyash/IPC-Bridge/blob/v0.4-sprint4/shared/telem0_protocol.h)
- [Linux driver](https://github.com/sheteshreyash/IPC-Bridge/blob/v0.4-sprint4/kernel/telem0_driver.c)
- [Userspace reader](https://github.com/sheteshreyash/IPC-Bridge/blob/v0.4-sprint4/user/telemetry_reader/main.cpp)
- [Sprint 4 project](https://github.com/sheteshreyash/IPC-Bridge/tree/v0.4-sprint4/firmware/stm32/cubeide_projects/sprint4-baremetal-2)
- [Container workflow](https://github.com/sheteshreyash/IPC-Bridge/blob/v0.4-sprint4/.github/workflows/container.yml)

## Exact archive comparison (2026-12-11)

- All three ZIPs passed CRC integrity checks. The repository snapshot HEAD names `feature/sprint5-realtime-integration`.
- Sprint 4: 160 non-build files match its repository working-tree counterpart after CRLF/LF normalization, with no missing or extra files in the compared set. Sprint 3: 152 files match by the same method. Debug/Release outputs were excluded. This compares working-tree files, not an independent checkout of the release tag.
- The supplied Git index does not track Sprint 4 `.project` or `.cproject`, although both are in the local archive. Sprint 4 `.cproject` still refers to `sprint4-baremetal` in builder paths. The separate Sprint 5 project corrects these paths and tracks its own metadata. Historical project files are unchanged.
- The supplied repository snapshot contains the Sprint 5 roadmap but neither the nine design documents in `docs/sprint5/` nor their index entries. Restore the previously delivered documents; preserve newer local edits if present.
- Actual SPI3 prescaler 128, clock 625 kHz, 64 MHz core, SPI1 mode 0 slave; original FreeRTOS tick 1 kHz and heap 15360 bytes. Existing ARM_CM4F port saves floating-point context and rejects Cortex-M7 r0p0/r0p1; verify CPUID on hardware.
- M1 uses a larger heap, four tasks, native FreeRTOS by-value queues under CMSIS-RTOS V2, and millisecond acquisition-observation timestamps (not yet the planned microsecond timebase). See [M1 implementation](m1_implementation.md).
