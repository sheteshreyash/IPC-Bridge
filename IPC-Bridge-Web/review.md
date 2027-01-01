# IPC Bridge review at e07d415

This review records the starting point for Sprint 7 and the original raw-channel console. The [3D viewer guide](../docs/sprint_notes/sprint7/sprint7.md) describes the current implementation and tests.

The [file inventory](file-review.csv) covers all 858 files tracked at commit `e07d415`. Each row includes the path, category, size and a SHA-256 prefix. Some rows include headings, declarations, project settings or image dimensions. Use the original manifests for integrity verification.

The local review covered 2,709 files in total. The counts below include generated files, caches and Git metadata. The published inventory omits these local paths and hashes. The integration review focused on project documentation and the data path. Repeated vendor sources and generated files were classified programmatically.

| Group | Files | Relevance |
| --- | ---: | --- |
| Documentation | 63 | Project, firmware and kernel READMEs, architecture, setup, tests, benchmarks and six sprint histories. Relative link checks found no missing local targets. |
| Visuals | 31 | 21 Mermaid files, one illustrative SVG and nine images. Earlier CS0 and dummy-data drawings are historical. |
| MCU projects | 126 | Five CubeIDE projects, startup code, application sources, MCU configurations, linkers and tests. |
| Vendor | 586 | 166 distinct content fingerprints across HAL, CMSIS and FreeRTOS copies. Keep these dependencies on the MCU. |
| IPC | 9 | Shared ABI, kernel driver, device tree, build files, C++ reader and two empty packet placeholders. |
| Bench tools | 28 | Fixture creation, stream checks, attitude recording, profiling, replay, qualification and experimental driver. |
| Build and repository | 15 | Scripts, five workflows, Docker build environment, license and repo controls. |
| Local build | 443 | Generated Debug, Release and userspace outputs. |
| Local tooling | 13 | IDE and local automation metadata. |
| Analysis cache | 740 | Type-checker and Python caches. |
| Git metadata | 655 | Local history, hooks, refs and object storage. Git consistency check passed. |

## Which implementation to extend

The [Sprint 6 evaluation](../docs/sprint_notes/sprint6/sprint6.md) changed only documentation and a chart relative to Sprint 5 commit `48e5473`. The active code remains in `sprint5-realtime-integration`. The [architecture overview](../docs/architecture/system_overview.md) and [general setup](../docs/setup/hardware_setup.md) describe Sprint 4. Follow the [CS1 guide](../docs/sprint_notes/sprint5/hardware_setup.md) and [integrated flow](../docs/sprint_notes/sprint6/design.md) for the live bridge.

| Stage | What survives into the dashboard design |
| --- | --- |
| [1 · UART](../docs/sprint_notes/sprint1/sprint1.md) | The serial console established diagnostics. Its dummy text format is obsolete for Jetson data. |
| [2 · Scheduling](../docs/sprint_notes/sprint2/sprint2.md) | The RTOS separated periodic work. Browser rendering belongs outside acquisition. |
| [3 · Linux](../docs/sprint_notes/sprint3/sprint3.md) | IRQ, SPI worker, FIFO, poll/read and the packet layout remain central. Some notes name H743 and CS0. The Sprint 3 CubeMX project targets H753, and the integrated bench uses H753 with CS1. |
| [4 · IMU](../docs/sprint_notes/sprint4/sprint4.md) | Sensor axes, gyro calibration, suspended mounting and magnetic caveats carry forward. Its standalone loop does not publish real SPI packets. |
| [5 · Integration](../docs/sprint_notes/sprint5/sprint5.md) | Ordered depth-eight estimator queue, independent latest-sample IPC mailbox, six-axis SPI and lower-rate UART diagnostics. |
| [6 · Evaluation](../docs/sprint_notes/sprint6/validation.md) | Reproduce timing, continuity and pressure behavior. T09 has an unresolved six-ID loss. T10 same-boot recovery and T11 unexpected boot remain open. |

## Code findings that affect the web service

1. [sprint5_app.c](../firmware/stm32/cubeide_projects/sprint5-realtime-integration/Core/Src/sprint5_app.c) publishes the calibrated sample independently to the estimator and IPC tasks. [s5_ipc.c](../firmware/stm32/cubeide_projects/sprint5-realtime-integration/Core/Src/s5_ipc.c) overwrites pending measurements, suppresses stale samples over 20 ms and increments the transfer ID on arm. The browser cannot reconstruct every acquisition from these IDs.
2. [s5_real.h](../firmware/stm32/cubeide_projects/sprint5-realtime-integration/Core/Inc/s5_real.h) encodes the exact [shared header](../shared/telem0_protocol.h) in little endian. Decode `<III6i`, with magic `0x54454C4D`, sequence, MCU timestamp, three signed mg and three signed mdps. Divide the six axes by 1,000 for g and °/s. Acceleration includes gravity and lacks full six-face calibration. Magic alone cannot validate payload integrity. Both files under `firmware/stm32/packet/` are empty.
3. [telem0_driver.c](../kernel/telem0_driver.c) has one FIFO per device. Line 127 removes each packet from it. Opening two files gives both readers access to the same queue. Line 116 waits even if the file was opened nonblocking. Use a separate reader thread and readiness checks. No web client should directly open the device. The driver does not verify actual SPI length or expose comprehensive drop counters. Its shared work item can coalesce ready edges. These are possible failure points, without evidence assigning T09 to any one of them.
4. The [C++ reader](../user/telemetry_reader/main.cpp) prints text and includes a binary-to-text fallback. It remains useful as a standalone check. [check_real.py](../tools/sprint5/check_real.py) provides the more appropriate unit, CSV, dummy-pattern and rollover reference. The dashboard continues through observed gaps for diagnosis. The strict checker intentionally stops on gaps.
5. [The bundled overlay](../kernel/dts/jetson/telem0_jetson_overlay.dts) is `reg = <0>`. The workflow compiles that older overlay. The tested hardware used `spi0.1` with a separate image. [setup_jetson_nano.sh](../scripts/setup_jetson_nano.sh) also checks an outdated overlay name. Avoid repeating provisioning on a working bench. The Dockerfile covers host builds and does not reproduce the running Tegra kernel.
6. [s5_format.h](../firmware/stm32/cubeide_projects/sprint5-realtime-integration/Core/Inc/s5_format.h) and [attitude.py](../tools/sprint5/attitude.py) define the relative orientation stream over USB. The MCU runs both filters against shared samples. The force vector on this dashboard is independent of the two angle estimates. Agreement between filters cannot establish absolute accuracy.

## Evidence rechecked on this laptop

I used the existing local captures named in your [evidence inventory](../docs/sprint_notes/sprint6/audit.md). The archived Release, Debug and pressure manifests verified. No capture was copied into the dashboard. The dashboard parser processed the following files offline, with replay sleeps disabled for this check.

| Capture | Included rows | Missing IDs | Recheck |
| --- | ---: | ---: | --- |
| Release | 12,000 | 0 | 99.948 Hz overall, 23 UART packet matches |
| Earlier Debug T09 | 64,000 | 0 | 99.967 Hz overall, 126 UART matches. Separate from the later failed T09 attempt. |
| T10 recovery | 2,000 | 0 | 99.975 Hz overall, 4 UART matches |
| T11 pressure | 1,314 | 187 | 43,580 → 43,768 then 1,000 consecutive intervals |

**Warmup matters.** In the raw T11 CSV, the first 113 warmup rows end at 11,491 and the next row starts at 43,253. Including that earlier break would add 31,761 missing IDs to the pressure result. It falls inside the 128 labelled warmup rows. The dashboard reports the measured window separately, preserving the source CSV. The jump alone cannot identify a cause.

The archived Release UART profiler reproduced 49.90% and 60.35% MCU idle at the two diagnostic delays. Those figures say nothing about the Jetson web server load. The [two endurance runs](../docs/sprint_notes/sprint5/bench_results.md) at 99.965 Hz remain separate previously reported observations. I did not repeat them.

## Build and verification record

- The original host regression script, all three qualification analysis tests, script syntax checks, CMake reader build and legacy device tree compilation passed. The local Debug and Release ELF hashes match the [Sprint 6 audit](../docs/sprint_notes/sprint6/audit.md).
- I built a clean export under a temporary directory. The default Arm GNU 10.2.1 linker rejected `READONLY` in the linker script. Selecting STM32CubeIDE's Arm GNU 13.3.1 toolchain resolved it without firmware edits. The qualification ELF, BIN and MAP passed their newly generated checksum manifest. Text, data and BSS were 44,980, 100 and 39,756 bytes. Matching sizes do not prove that binary was flashed.
- The five checks for the original console passed. The actual HTTP handler was exercised with in-memory requests and pipes, including two simulated consumers. The original C generator's 1,002 binary frames decoded with one timestamp wrap and no missing IDs. A Node harness with simulated DOM and canvas checked demo mode, pause, scrubbing, resume, pressure replay and CSV window selection. The generated sensor graphic was inspected separately.
- This workspace had no Jetson device and blocked TCP sockets and browser startup. I could not verify real browser rendering, a listening network port, live SPI reads, SSH, or target resource use. No service was installed, no hardware was flashed, and the original checkout was left clean. See the [bench steps](../docs/sprint_notes/sprint7/sprint7.md#deploy-the-viewer-on-the-jetson) to validate those boundaries.
