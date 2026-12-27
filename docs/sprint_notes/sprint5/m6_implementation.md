# M6 — Release profiling and end-to-end telemetry

[Back to Sprint 5](sprint5.md) · RC1 bench record · 27 December 2026

M6 answers two questions. Can the STM32 estimate attitude while the Jetson reads real IMU data at 100 Hz? What happens when the Jetson falls behind?

The Release build delivered **12,000 consecutive packets at 99.948 Hz** and exceeded the 30% CPU idle target at both logging rates. When the Linux reader paused, its FIFO filled. The STM32 kept transmitting and the reader recovered. Both [long Jetson stream tests](bench_results.md) passed. System-level evidence review and recovery without restarting the STM32 remain open.

## How the bridge works

See the [system block diagram, sample flowchart, SPI sequence and timing diagrams](diagrams.md).

1. The NUCLEO-H753ZI reads the MPU9250 over SPI3, applies startup gyro bias correction and timestamps each sample. The AK8963 supplies magnetic observations when available.
2. The attitude task processes samples in order. Mahony and the error-state Kalman filter (ESKF) estimate orientation relative to a shared starting pose. The laptop receives periodic snapshots over USART3. See [M4 estimation](m4_implementation.md) and [M5 plotting](m5_implementation.md).
3. The IPC task takes the newest eligible accelerometer and gyro sample, prepares a [36-byte packet](ipc_contract.md), arms SPI1 and raises PB1 (DATA_READY). The Jetson responds by selecting PA4 through CS1 and clocking the packet.
4. The Linux driver checks the packet magic and queues the packet. A program reads one packet at a time from `/dev/telem0`. The six values are acceleration in mg and angular velocity in millidegrees per second. For angles or magnetic data, use the laptop UART capture.

### Reading the counters

| Where to look | Meaning | What to check |
| --- | --- | --- |
| `S5 STATE` | Sensor and attitude status | `STATE:3` is run mode. Check sample validity, queue drops and reference epoch. |
| `S5_IPC REAL` | STM32 SPI transactions | `ARM` counts attempts and `DONE` counts completions. A difference of one with `BUSY:1` can be an in-flight transfer. |
| `TO`, `RST`, `SKIP` | Timeouts, SPI1 recoveries and skipped source sequences | A peripheral recovery does not imply a board reboot. Source skips can occur even with consecutive packet numbers. |
| `S5_TX` | Latest completed packet | Match `SEQ` and `US` with the Jetson CSV. `SRC` is the sensor sequence. Repeated snapshots may describe the same packet. |
| `S5_ATT` | Periodic estimator snapshot | Check validity flags, frame number and epoch. The UART reports less frequently than the sensor runs. |
| Jetson CSV | Packets actually read by Linux userspace | Check sequence continuity independently. A completed SPI transfer can still be dropped by a full FIFO. |

## Reproduce the short test

Use the [CS1 wiring and driver checks](hardware_setup.md) first. Keep both boards powered. Commands assume the checkout locations used on this bench. Each capture needs a fresh output name.

### 1. Ubuntu laptop — build and record

Import [the Sprint 5 CubeIDE project](../../../firmware/stm32/cubeide_projects/sprint5-realtime-integration/). Clean and build **Release**. Confirm `-Os -mfpu=fpv5-d16 -mfloat-abi=hard` in the compiler output. Select `Release/sprint5-realtime-integration.elf` explicitly when flashing. The local RC1 launch configuration selects Debug. Git ignores `*.launch`, so a clean checkout may require creating a launch configuration. Run without breakpoints.

Install the [UART dependencies](m5_implementation.md) on the laptop. Close HTerm. Start the recorder, press Nucleo RESET once when prompted and keep this terminal open. Add `--plot` for a live graph. For unattended capture, leave plotting off.

```bash
cd ~/Documents/IPC-Bridge
mkdir -p "$HOME/s5-evidence"
RUN_DIR=$(mktemp -d "$HOME/s5-evidence/m6-release-XXXXXXXX")
echo "$RUN_DIR"
git rev-parse HEAD > "$RUN_DIR/revision.txt"
sha256sum firmware/stm32/cubeide_projects/sprint5-realtime-integration/Release/*.elf > "$RUN_DIR/firmware-sha256.txt"
/usr/bin/python3 -s tools/sprint5/attitude.py --port /dev/ttyACM0 --wait-boot \
    --csv "$RUN_DIR/attitude.csv" --raw "$RUN_DIR/uart.log"
```

Let the suspended board settle. In a second laptop terminal, inspect the printed directory's `uart.log`. Wait for `STATE:3`, `SV:1` and advancing `DONE` before starting the Jetson reader. Avoid further resets.

### 2. Jetson Nano — capture one stream

Use one reader. Keep the printed **Jetson** directory for the next step. The check normally takes about two minutes and exits by itself.

```bash
cd ~/IPC-Bridge
JET_DIR=$(mktemp -d "$HOME/m6-release-XXXXXXXX")
echo "$JET_DIR"
git rev-parse HEAD > "$JET_DIR/jetson-revision.txt"
sudo -v
grep telem /proc/interrupts > "$JET_DIR/irq-before.txt"
sudo python3 -u tools/sprint5/check_real.py --warmup 128 --count 12000 \
    --min-seconds 110 --csv "$JET_DIR/release-test.csv" 2>&1 | tee "$JET_DIR/check.txt"
echo "${PIPESTATUS[0]}" > "$JET_DIR/exit-code.txt"
grep telem /proc/interrupts > "$JET_DIR/irq-after.txt"
cat "$JET_DIR/exit-code.txt"
```

Use Bash for this pipeline. Require exit code 0 and `PASS 12000 consecutive frames (stream)`. A CSV can exist after an interrupted or failed check.

### 3. Ubuntu laptop — compare both ends

Keep recording until the Jetson finishes and the UART shows at least 60 seconds of the slower reporting phase. Stop the laptop recorder with Ctrl+C. In the same terminal, enter the remote directory starting with `/home/shrey/` when prompted. The laptop directory starts with `/home/shreyash/`.

```bash
set -o pipefail
read -r -p "Jetson directory: " JET_DIR
mkdir -p "$RUN_DIR/jetson"
JETSON=shrey@10.42.0.63  # Replace with your Jetson login and address.
scp "${JETSON}:${JET_DIR:?Enter the remote capture directory}/*" "$RUN_DIR/jetson/" &&
test "$(cat "$RUN_DIR/jetson/exit-code.txt")" = 0 &&
python3 tools/sprint5/check_real.py --csv "$RUN_DIR/jetson/release-test.csv" \
    --uart "$RUN_DIR/uart.log" | tee "$RUN_DIR/overlap.txt" &&
python3 tools/sprint5/s5_profile.py "$RUN_DIR/uart.log" | tee "$RUN_DIR/profile.txt"
```

Replace the SSH address if your Jetson uses a different one. Check both outputs. The profiler checks window lengths but does not fail automatically for low idle time. Compare each printed idle percentage with 30%. A successful comparison covers only shared sequence and timestamp pairs. A missing match calls for checking the capture windows and boot identity first.

## What changed in M6

The firmware reports timing and health in `Core/Src/sprint5_app.c`. It starts a timer at the first valid run sample. After 60 seconds the debug task changes its delay from 200 to 1,000 ms. The sensor target stays at 100 Hz. Formatting and transmission add time to the reporting interval.

The profiler needs at least 45 usable seconds at each delay. It compares DWT cycle counts with elapsed MCU time. Idle is the sum of idle durations divided by the sum of usable durations. The task-switch accounting charges interrupt time to the interrupted task. Fusion elapsed time includes preemption. A window peak is different from an average update cost.

| Measurement | Debug (`-O0`) | Release (`-Os`) |
| --- | ---: | ---: |
| CPU clock | 64 MHz | 64 MHz |
| ELF text section | 76,444 B | 44,980 B |
| Idle at 200 ms delay | 14.36% | 49.90% |
| Idle at 1,000 ms delay | 21.62% | 60.35% |
| Highest reported fusion elapsed time | 4.096 ms | 1.190 ms |

Release provided 58.6 s and 749.9 s of usable profiling data respectively. Minimum free heap was 16,456 bytes. The smallest observed stack margin was the debug task with 311 of 768 words free (40.5%), above the 25% target. Recheck under stress.

## Bench results and limits

The run names below identify local evidence folders under `~/s5-evidence/`. The ZIP contains source and documentation. Keep raw captures and binaries with the bench evidence.

| Run | What the test established |
| --- | --- |
| T09 Debug · `m6-t09-cs1-MOOpXJfU` | 64,000 consecutive packets in 640.204 MCU seconds at 99.967 Hz. P99 absolute jitter was 0 µs and maximum jitter was 10,000 µs. All six axes matched at 126 overlapping packets. Four source skips occurred in the wider UART capture. |
| Release · `m6-release-Os-dvbr8Yx0` | 12,000 consecutive packets in 120.053 MCU seconds. P99 absolute jitter was 0 µs and maximum jitter was 1,000 µs. All 23 overlaps matched. The longer MCU capture ended at 81,283 completions with zero source skips. |
| T10 host absent · `m6-t10-6F3PAhfJ` | Completions stopped at 6,078. The MCU recorded 929 timeouts and 929 SPI1 recoveries while sensor sequence advanced to 20,556. USB capture ended when the Nucleo was disconnected. |
| T10 restart · `m6-t10-recheck-hBtpOB6j` | After both boards restarted, 2,000 consecutive packets arrived at 99.975 Hz. All four overlaps matched. The recorder reported 71 valid pairs and one discontinuity. This run cannot establish recovery within one MCU boot. |
| T11 slow reader · `m6-t11-qnu6fNOO` | The Jetson reader paused for three seconds, detected one 187-packet gap, then recovered for 1,000 consecutive intervals. Exit code was 0. See the sequence analysis below. |

Debug T09 used revision `3bfff5cb006ef724355e3bb2adbaf7c5fbd6dbb8` on both machines. The archived Release ELF has SHA-256 `d766675041d1b740cd7ec1fe12d97acbbeb50243ecf1cddcbc0802fe9ac51765`. The RC1 working tree included local profiling changes in `sprint5_app.c`. Record the exact source revision and build settings when reproducing the binary.

### Attitude estimates

The Release recorder collected 1,052 snapshots. The first 101 preceded paired validity. All subsequent 951 pairs were valid in one epoch with zero recorded gaps or ESKF errors. The ESKF used 939 of 942 valid magnetic snapshots. The magnetic overrun counter reached 519 and needs review.

| Mahony versus ESKF | RMS difference | 95th percentile absolute difference | Maximum absolute difference |
| --- | ---: | ---: | ---: |
| Roll | 0.1023° | 0.1220° | 0.4510° |
| Pitch | 0.4490° | 0.5640° | 0.7560° |
| Yaw | 1.1320° | 1.4240° | 2.0150° |

Both filters use the same suspended, inverted IMU. Their agreement cannot establish true angle error or absolute heading. Use an independent reference for accuracy testing.

### Why T11 lost 187 packets

The Jetson run `m6-t11-q0PINSJf` paused after packet 43,467. The driver kept receiving data. The reader then drained 113 buffered packets through 43,580. The next packet was 43,768, leaving 187 missing sequences. The observed total of 300 packets fits three seconds at 100 Hz.

The driver requests 64 × 36 = 2,304 bytes. Linux rounds the byte FIFO allocation to 4,096 bytes, enough for 113 complete packets. This explains why the observed depth exceeds 64. The paired STM32 log shows `DONE` advancing from 43,196 to 43,724 to 44,252 with zero reported timeouts, errors, resets or source skips. The evidence supports Linux FIFO overflow during the pause. The recorder later detected another boot banner. Its cause remains unknown.

Repeat this test separately from nominal captures. Start the UART recorder first. On the Jetson, stop other readers and run `sudo python3 tools/sprint5/t11_reader.py "$JET_DIR/pressure.csv"` in a fresh evidence directory. Save IRQ snapshots and kernel messages from the same interval. A paused reader still allows kernel SPI transactions.

## Before release

Use the [validation plan](validation_plan.md) for acceptance criteria. Keep fault tests separate from nominal captures.

- **T05, T10 and T11.** Test firmware queue pressure and workqueue coalescing separately. Demonstrate a controlled interruption of SPI service and recovery within one MCU boot. Keep both boards powered. Review the unexpected boot and electrical isolation first.
- **T09.** Align MCU, IRQ, driver and reader counts over at least 600 seconds on Release. Require at least 99.9% delivery of armed packets, explain losses and investigate duplicates or bad magic. A checker pass alone covers only the reader window.
- **T12–T14.** Archive replay, drift and reference measurements, plus a live plot. Record calibration limitations and any approved scope changes.
- **T15.** The two reader runs passed. Reuse saved logs first. For reproduction use separate fresh directories and the options below. Let each command finish. Retain the logs and verify the wrap count in the second run.

| Separate Jetson runs | Checker options after `--warmup 128` |
| --- | --- |
| At least one hour | `--count 380000 --min-seconds 3600` |
| More than 72 minutes with observed timestamp rollover | `--count 460000 --min-seconds 4321 --require-wrap` |

- **T16.** Verify the CS1 deployment, clean build, CI and evidence hashes. Follow the [release checklist](ci_release.md) before tagging the reviewed main commit.
