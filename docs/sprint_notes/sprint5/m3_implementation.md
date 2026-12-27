# IPC-Bridge Sprint 5 | M3 bench guide and progress record

> Historical milestone. For RC1 use [CS1 on physical pin 26](hardware_setup.md) and the [M6 procedure](m6_implementation.md).

Branch `feature/sprint5-realtime-integration` from `v0.4-sprint4`. M2 checkpoint committed per operator. Record its actual hash with `git rev-parse HEAD` before applying M3. This guide is provisional until the final repository and bench evidence are reviewed.

## Progress and acceptance evidence

| Step | Work | Evidence or remaining action |
| --- | --- | --- |
| M0.1 | Establish branch, design and acceptance plan | Sprint 4 baseline d16bbef, Sprint 5 planning and Jetson inventory |
| M1.1 | Move SPI3 acquisition and gyro bias calibration to a sensor task | MPU WHO 71, AK WIA 48, 500 stationary samples |
| M1.2 | Queue ordered samples to Mahony and publish latest snapshots for UART | Running state 3, valid attitude and no reported queue drops in the latest excerpt |
| M2.1 | Preserve the 36-byte contract and test deterministic packets | Laptop and Jetson offline tests each passed 1,000 frames |
| M2.2 | Arm SPI1 in interrupt mode and recover from absent master | Unplugged timeout and reset path observed |
| M2.3 | Build the Tegra module, verify binding and GPIO 200 rising IRQ | spi0.0, /dev/telem0 and interrupt registration observed |
| M2.4 | Restore PA4 hardware NSS input, PB1 idle low and sensor task after regeneration | Working simultaneous IMU and IPC capture |
| M2.5 | Reproduce FIFO overflow and exclude backlog in one open reader | 128 initial frames excluded per measured run. Drops before each window remain real |
| M2.6 | Validate consecutive dummy transfers | See measurements below. Late-clock, truncated-transfer and stress recovery remain open |
| M3 | Stream measured acceleration and corrected angular rate | Implementation supplied. Clean target build, physical tests and UART matching pending |
| M4 | Calibration and error-state filter | Replay, covariance and bias checks, compare Mahony with ESKF on identical data |
| M5 | Define versioned attitude output and capture contract | Preserve legacy endpoint. Live analyser and graphics move to Sprint 6 |
| M6 | Integration, endurance, CI and release | Complete fault tests and performance evidence, review final ZIP, finish docs and PR, tag validated main v0.5-sprint5 |

### Reported Jetson dummy runs, 24 December 2026

| Count | First–last | Read seconds | (N−1)/span Hz |
| ---: | ---: | ---: | ---: |
| 1,000 | 71516–72515 | 9.988 | 100.020 |
| 10,000 | 73965–83964 | 99.907 | 100.083 |
| 60,000 | 89672–149671 | 599.616 | 100.062 |

71,000 strict checks passed in three windows. The last window was 0.384 s short of 600 s. The supplied UART excerpt covers ARM 90882–103128 with 105 IPC reports and 525 sensor reports, all STATE 3. The excerpt shows zero transport errors, timeouts, resets, NSS blocks, fusion gaps and queue drops. It cannot establish full-run MCU statistics, CPU headroom or one-way latency. Reader pauses have produced FIFO drops. Count accepted packets and arms across the same interval for delivery statistics.

## Firmware integration

Apply to the working M2 tree only. Preserve the flashed configuration and do not regenerate CubeMX. Check the actual M2 task wrapper calls Sprint5_SensorTask, SPI1 uses hardware NSS on PA4 AF5 with pull-up, PB1 starts low, and MPU CS remains PD14. This patch leaves those files untouched. Keep the existing STM32 SPI3, Mahony, SPI1 IT recovery, kernel module and shared ABI. The M2 dummy checker is retained for rollback to M2 firmware.

SensorTask publishes a separate one-item FreeRTOS queue after calibration and successful acquisition. IpcTask blocks until a new item arrives. The newest item replaces pending data without delaying fusion. The TX buffer stays unchanged while armed. No dummy fallback occurs during warmup, calibration or absence of measurements. A delayed master can still lose an already armed packet. Recovery and the 50 ms timeout remain subject to M2 limitations.

| Byte offset | Type | Meaning |
| --- | --- | --- |
| 0 | u32 | 0x54454C4D |
| 4 | u32 | SPI arm sequence starting at 0, including later timeouts |
| 8 | u32 | HAL tick at data-ready observation before burst read, times 1000 modulo 2^32. Microsecond units with millisecond resolution |
| 12,16,20 | i32 | MPU axes X,Y,Z in milli-g, gravity included, accel calibration skipped |
| 24,28,32 | i32 | MPU axes X,Y,Z in millidegrees/s after stationary gyro bias subtraction |

Fields are little endian. Keep the suspended mounting and sensor axes. The inverted Z component can be negative. No body rotation, timestamps from the Jetson, magnetometer, attitude, CRC or mode flag are encoded. Select M3 explicitly and confirm S5_IPC REAL. Dummy detection is a heuristic. Clock wrap is handled by unsigned deltas. Start new captures after resets.

SKIP counts source sequence gaps at the consumer including overwrites, failed reads and rejected samples. REJ counts clipped or implausible conversions and may overlap SKIP. STALE counts consumed samples older than 20 ms before arming. NSS_LOW counts skipped opportunities. Do not add these counters together. S5_TX reports the last completed packet, with its arm SEQ and sensor SRC. A repeated UART snapshot need not mean duplicate SPI frames. Compare the six integers by SEQ and US, never by adjacent S5 STATE lines.

## Bench procedure

1. On the laptop, from the repository root run `sh tools/sprint5/test_real.sh`. Check M2 remains available with `sh tools/sprint5/test_dummy.sh`. Refresh the correct CubeIDE project, clean, build and flash. Keep the IMU still until STATE 3, G 1, SV 1. Verify UART at 115200 8N1. Attitude validity may follow IPC startup.
2. Use the existing verified wiring and loaded module. Copy the checker from the laptop using `scp tools/sprint5/check_real.py shrey@10.42.0.63:~/check_real.py`. The Jetson needs Python 3.6 or later. If the module was lost on reboot load it from ~/IPC-Bridge/kernel with sudo insmod ./telem0_driver.ko. Verify /dev/telem0 and IRQ growth. Use one reader.
3. Log HTerm as text throughout. On Jetson use a fresh filename per run. The checker refuses to overwrite existing CSVs. Run the following after calibration.

```bash
sudo python3 ~/check_real.py --warmup 128 --count 1000 --test still --csv /tmp/m3-still.csv
sudo python3 ~/check_real.py --warmup 128 --count 1000 --test move --csv /tmp/m3-move.csv
sudo python3 ~/check_real.py --warmup 128 --count 6000 --csv /tmp/m3-rate.csv
```

1. Keep still for the first run. During the second, gently rotate one axis at a time without pulling jumpers. Check reversal signs and return to rest. The bench thresholds are provisional. Still expects mean magnitude 850–1150 mg and peak axis rate at most 5 deg/s. Motion requires at least one axis reaching 10 deg/s. Stream checks sequence, timestamp intervals, range and timing. Targets are 95–105 Hz MCU rate and p99 absolute jitter at most 2 ms around 10 ms. Inspect peak jitter and all counter changes even on PASS. The warmup is excluded. A gap inside the measured window fails. The host timestamp is monotonic receipt time, not synchronized to MCU time.
2. On the laptop, save the same-run serial log to /tmp/m3-uart.txt and retrieve the capture.

```bash
scp shrey@10.42.0.63:/tmp/m3-move.csv /tmp/m3-move.csv
python3 tools/sprint5/check_real.py --csv /tmp/m3-move.csv --uart /tmp/m3-uart.txt
```

Require multiple overlapping S5_TX matches across both stationary and moving samples. The checker fails on no overlap or any matched mismatch. Review direction by hand. A PASS with a single overlap proves just that row. Preserve the CSV, UART, before/after IRQ and driver logs. Archive them outside source control until evidence review. Run a longer 60,100-frame real stream after the shorter checks and measure elapsed duration. Record independent T10/T11 fault tests, 60-minute stability and a separate >72-minute wrap test before release. Include CPU, stack, jitter, loss and timing limitations. Defer live plotting to Sprint 6.
