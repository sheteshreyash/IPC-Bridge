# Sprint 5 M1 — Scheduled sensor acquisition and attitude estimation

Status: implementation candidate; hardware acceptance pending. No SPI1 transport, Linux driver change or ESKF in this milestone.

## Build and install

Import `firmware/stm32/cubeide_projects/sprint5-realtime-integration` as an existing CubeIDE project (do not copy into the workspace). Clean Debug build; flash only this project. Do not regenerate the IOC yet: custom RTOS configuration, linker reservations and task integration must be retained and rechecked if generated. No pin, clock, sensor range or sensor driver changes. Leave Jetson disconnected during this test; DATA_READY remains low and no SPI1 transfer is armed.

The project uses the original hard-float Cortex-M7 build flags and the supplied ARM_CM4F FreeRTOS port, which rejects M7 r0p0/r0p1. Confirm CPUID if scheduler startup fails; use the revision-appropriate port rather than bypassing its assertion.

## Implemented

| Task | Priority | Stack bytes | Behavior |
| --- | --- | ---: | --- |
| SensorTask | High | 4096 | Sole SPI3 owner; initialize, 3-second warmup, 500 stable gyro samples, AK8963 init, data-ready polling with RTOS sleeps |
| AttitudeTask | AboveNormal | 4096 | Ordered depth-8 queue; existing Mahony filter; 50 stable samples for reference |
| DebugTask | Low | 3072 | UART snapshots, approximately 4–5 Hz; health every fifth report |
| LedTask | Low | 1024 | Green heartbeat, 500 ms delay |

FreeRTOS heap increased to 32768 bytes; linker minimum MSP stack reservation 4096 bytes. Stack overflow and allocation failure hooks set `sprint5_fault` (1 and 2 respectively) and red LED, then stop. Initial budgets are not measured. The supplied driver still uses short HAL busy-waits during initialization and a 20 ms SPI timeout; assess timing before optimization. TIM6 remains HAL tick and SysTick remains RTOS tick. No DMA changes.

Ordered queue drops new sample when full and counts QDROP. Independent length-one sensor report mailbox and attitude result mailbox are copied by value; no cross-task pointers. `N` counts accepted sensor samples; `SEQ` advances on successful and failed acquisition attempts, so queue loss or acquisition failure creates a sequence discontinuity. `ASEQ` identifies the attitude snapshot, which may lag `SEQ`. Millisecond timestamps are recorded after observing data-ready and before reading sensor registers; a microsecond timebase is deferred until IPC work. This is not the sensor's hardware timestamp.

The unchanged Mahony estimator consumes bias-corrected gyro and real, not six-face-calibrated, acceleration. Fresh aligned AK8963 readings only are used. Clipping, sequence discontinuity, invalid 2–30 ms integration interval, numeric failure or a queue timeout invalidate orientation; after a new stationary window the reference is re-established, and EPOCH increments. Angles may be held while invalid. Never interpret invalid output or an epoch change as continuous orientation. Local magnetic reference is not compass north.

## UART at 115200 8N1

`STATE`: 0 startup, 1 warmup, 2 calibration, 3 running, 4 MPU initialization failed (reset after correcting wiring). `CAL` is current stable window (target 500); `G` gyro bias valid; `MAG` magnetometer initialized; `WHO` MPU identity and `WIA` AK identity. `N` accepted count; `SV` latest acquisition valid; `DT` interval in ms; `ERR` acquisition errors; `QDROP` dropped estimator queue entries; `M` accepted magnetic samples; `MR` local field reference; `A`/`MV` accelerometer/mag correction used; `V` attitude valid and fresh; `EPOCH` reference generation; `GAP`, `CL`, `ME` timing/sequence, clipping, math errors. `ACC_MG`, `GYRO_MDPS`, `RPY_MD` are milli-g, millidegrees/s and relative millidegrees.

`S5_HEALTH` reports free/minimum-ever heap bytes, minimum unused stack words (Sensor, Attitude, Debug, LED; 4 bytes per word), fresh magnetic sample values in 0.1 uT (`MAGV` distinguishes missing data), magnetometer not-ready/overflow/error/overrun counts and gyro bias in mdps. A not-ready count need not be zero. `ME` in this health line means magnetometer errors, unlike estimator `ME` in `S5`.

## Bench acceptance (not yet performed)

1. Green LED toggles, startup STATE progresses, WHO=71, CAL reaches 500 with sensor still, G=1; WIA=48 and MAG=1 for nine-axis mode.
2. STATE=3, SV=1, N increases by roughly 100/s; DT near 10 ms. V=1 after stable reference; EPOCH=1. ERR/QDROP/GAP/CL/ME ideally remain zero in nominal motion.
3. Rotate gently in each axis, return to initial position; compare RPY and repeat a stationary log. No full magnetic or accelerometer calibration claim.
4. Inspect Live Expressions `roll_deg`, `pitch_deg`, `yaw_deg`, `attitude_valid`, `sprint5_epoch`, `sprint5_fault` and four `sprint5_*_stack_words` variables. Compare high-water marks to allocated words, initial margin target >=25%. Record minimum heap; fault=0.
5. Capture at least 10 minutes of UART, check observed rate, gaps and errors. Repeat boot. Deliberate sensor fault on a safe bench and recovery test separately; initialization failure is reset-required. Dynamic accuracy, long endurance and measured execution time/jitter remain pending.

## Checks performed

- All original Sprint 4 sensor driver, calibration and Mahony files retained without functional edits.
- Seven application translation units compiled to Cortex-M7 ARM objects with Clang using supplied HAL/CMSIS/FreeRTOS headers and minimal substitute C-library declarations (including a compile-only newlib reentrancy placeholder). Not a full GCC compile/link, no executable produced from those objects.
- Host GCC + UBSan: original Mahony synthetic tests and new S5Fusion tests pass (reference, wrap, yaw, gap/drop/clipping, timeout and stationary reacquisition). No execution of the actual RTOS/HAL tasks on hardware here.
- Metadata XML parses; archive contains no Debug/Release binaries, no `.git`. Use the CubeIDE compiler and original libraries to perform final build/flash.

## Next step

Only after M1 bench acceptance, restore Sprint 3 SPI1 with dummy packets, add timeout/recovery and inspect Jetson IRQ/transfer-buffer handling. Then substitute real data, with 36-byte ABI unchanged and explicit units. No changes to Sprint 1–4 or kernel in M1.
