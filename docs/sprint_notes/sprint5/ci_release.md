# Sprint 5 build and release record

The integrated baseline is tagged `v0.5-sprint5` at `48e5473`. The [documentation workflow](../../../.github/workflows/docs-check.yml) checks nested sprint paths, diagram assets and relative links. The [STM32 workflow](../../../.github/workflows/stm32-build.yml) runs host tests, checks qualification scripts, compiles and links the -Os firmware and checks generated artifacts.

See the [reproduction guide](../sprint6/reproduce.md) for commands and the [assessment](../sprint6/validation.md) for evidence boundaries. A workflow definition describes the intended checks. A passing build requires the run result for the relevant revision.

## Original planning checklist

The following items preserve the historical plan. They include proposals beyond the checks implemented in the tagged revision.

- Preserve historical project folders. Fix scoped `.gitignore` exceptions for actual Sprint 4 folder and new Sprint 5 folder after reviewing metadata for secrets/absolute paths. Verify `.project`, `.cproject`, `.ioc`, linker scripts and relevant `.settings` or an equivalent reproducible headless build definition. Exclude build output and host tests from target compilation.
- Pin/document ARM GCC, Cube firmware/HAL, FreeRTOS and container base image versions. Add ARM toolchain to reproducible build environment or separate image.
- Build/link Sprint 5 firmware in CI using a supported headless or exported build; produce ELF, BIN, MAP and build metadata as artifacts, retain warnings and size report. Do not claim target firmware build until job actually compiles and links it.
- Run C/C++ host tests (protocol bytes, estimator replay, boundary and fault tests), reader build, docs/lint. Build Jetson kernel module only against matching configured headers/toolchain; record vermagic, architecture and actual deployment evidence. Generic host CI cannot prove hardware SPI or IRQ behavior.
- Publish image on main and approved release tags; use metadata-action rules to produce `main`, `latest` (main only), version tag and immutable SHA/digest reference as appropriate. Do not let a feature push overwrite latest. Verify digest and record in release notes. GHCR build environment is distinct from Jetson runtime and firmware binaries.

## Branch workflow

Start from verified main; feature branch `feature/sprint5-realtime-integration`. Documentation commit first. Prefer small milestone commits and PR review. Do not move previous tags. Verify both CI and hardware acceptance, then merge PR. If squash merge is used, verify content against resolved feature tip rather than ancestry of old commits. Create annotated `v0.5-sprint5` on verified final main commit; push and publish GitHub release with measured results, known limitations, artifact hashes and instructions. Delete feature branch only after merge and tag checks.

Suggested commit sequence: docs plan; build baseline; RTOS sensor service; dummy transport; real packet source; Linux hardening; ESKF and replay; extended telemetry and visualization; CI/benchmarks; release. Exact file names and commits may evolve after audit.
