# Build, CI/CD and release plan

Status: planned.

## Baseline

Current `container.yml` publishes the build image on pushes to main. The current Dockerfile provides host and AArch64 tooling, not a full ARM bare-metal firmware build environment. Tag-specific container publishing and complete STM32 compilation are Sprint 5 improvements; a successful toolchain-install check is not a firmware build.

## Required changes (later, not in this documentation patch)

- Preserve historical project folders. Fix scoped `.gitignore` exceptions for actual Sprint 4 folder and new Sprint 5 folder after reviewing metadata for secrets/absolute paths. Verify `.project`, `.cproject`, `.ioc`, linker scripts and relevant `.settings` or an equivalent reproducible headless build definition. Exclude build output and host tests from target compilation.
- Pin/document ARM GCC, Cube firmware/HAL, FreeRTOS and container base image versions. Add ARM toolchain to reproducible build environment or separate image.
- Build/link Sprint 5 firmware in CI using a supported headless or exported build; produce ELF, BIN, MAP and build metadata as artifacts, retain warnings and size report. Do not claim target firmware build until job actually compiles and links it.
- Run C/C++ host tests (protocol bytes, estimator replay, boundary and fault tests), reader build, docs/lint. Build Jetson kernel module only against matching configured headers/toolchain; record vermagic, architecture and actual deployment evidence. Generic host CI cannot prove hardware SPI or IRQ behavior.
- Publish image on main and approved release tags; use metadata-action rules to produce `main`, `latest` (main only), version tag and immutable SHA/digest reference as appropriate. Do not let a feature push overwrite latest. Verify digest and record in release notes. GHCR build environment is distinct from Jetson runtime and firmware binaries.

## Branch workflow

Start from verified main; feature branch `feature/sprint5-realtime-integration`. Documentation commit first. Prefer small milestone commits and PR review. Do not move previous tags. Verify both CI and hardware acceptance, then merge PR. If squash merge is used, verify content against resolved feature tip rather than ancestry of old commits. Create annotated `v0.5-sprint5` on verified final main commit; push and publish GitHub release with measured results, known limitations, artifact hashes and instructions. Delete feature branch only after merge and tag checks.

Suggested commit sequence: docs plan; build baseline; RTOS sensor service; dummy transport; real packet source; Linux hardening; ESKF and replay; extended telemetry and visualization; CI/benchmarks; release. Exact file names and commits may evolve after audit.
