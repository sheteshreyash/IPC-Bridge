# IPC Bridge v0.5-sprint5 — real-time IMU telemetry

**Tagged bench baseline** · [Final system evaluation](../sprint6/sprint6.md). The bench candidate passed short Release stream and CPU headroom checks. The [endurance record](bench_results.md) adds two separate Jetson runs of 380,000 and 460,000 consecutive packets at 99.965 Hz. Each observed one timestamp wrap. A separate T09 run stopped at a six-packet gap.

## What changed

Sprint 5 combines the Sprint 4 IMU pipeline with the Sprint 3 Linux transport. A NUCLEO-H753ZI reads the MPU9250 over SPI3. FreeRTOS distributes samples to parallel Mahony and error-state Kalman estimators and a separate SPI1 telemetry task. The Jetson Nano clocks each packet after a DATA_READY edge.

Applications continue reading 36 bytes from `/dev/telem0`. The six signed channels now carry measured acceleration in mg and bias-corrected angular velocity in millidegrees per second. The packet has no mode field. Verify `S5_IPC REAL` on UART. Relative attitude and magnetic observations are available separately through the versioned UART stream.

## Bench evidence

| Configuration | Jetson reader | Cross-check against UART |
| --- | --- | --- |
| Debug at 64 MHz | 64,000 consecutive packets in 640.204 MCU seconds, 99.967 Hz | 126 shared packets matched on all six axes |
| Release at 64 MHz, `-Os` | 12,000 consecutive packets in 120.053 MCU seconds, 99.948 Hz | 23 shared packets matched on all six axes |

- Release CPU idle was 49.90% at the 200 ms debug delay and 60.35% at 1,000 ms. The measured peak fusion elapsed time was 1.190 ms including preemption.
- All 951 paired Release snapshots after initialization were valid. Magnetic corrections were reported in 939 snapshots. The suspended IMU had no independent orientation reference, so filter agreement measures consistency only.
- During a three-second userspace pause the driver filled its FIFO. The reader observed 187 missing packets and then 1,000 consecutive intervals. A separate restart test delivered 2,000 consecutive packets after both boards restarted.

The longer STM32 counter window and shorter Linux capture cover different intervals. These results establish continuity within the checked reader windows. They do not establish a total delivery fraction for the entire run.

## Reproduce the result

1. Review the [diagrams](diagrams.md) and [hardware setup](hardware_setup.md). The tested Jetson uses CS1 on physical pin 26 and GPIO200 on pin 31. The older CS0 overlay is incompatible with this setup as written.
2. Run `sh tools/sprint5/verify.sh` from the repository root. Select Release in STM32CubeIDE and confirm the ELF before flashing.
3. Follow the [M6 capture procedure](m6_implementation.md). Preserve the firmware hash, revisions and logs for each run.

## Open qualification work

- Reconcile delivered packets with aligned counters under Release, test queue and IRQ pressure, and verify recovery within one MCU boot. Investigate the unexpected boot banner and the power sequencing issue before further independent power cycling.
- Archive and align the completed endurance windows with system health logs. Classify the T09 gap. Review magnetic overruns and document reference accuracy, replay and drift limitations.
- CS1 reproduction passed from the existing CS0 test image. Verify the clean target build and CI on the release commit. Record evidence or an explicitly approved scope decision for each [acceptance test](validation_plan.md).

This is a bench prototype. It has no flight qualification.
