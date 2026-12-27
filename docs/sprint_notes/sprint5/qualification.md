# Sprint 5 · Final bench procedure

This is a test plan. Fill in verdicts only after reviewing each capture. Use one reader, one MCU boot per experiment and a fresh directory for every attempt. Existing [M6 measurements](m6_implementation.md) remain separate.

## 1. Select the correct build and driver

Use the [CS1 wiring](hardware_setup.md) and the known working Jetson boot entry. Keep both boards powered throughout testing. The earlier restart issue is unresolved. Do not disconnect live signals, power-cycle one board independently or reload a driver under load. Keep the suspended IMU clear of vibration during startup.

On the **laptop**, run from the repository root after extracting the files, including the hidden workflow. Review local changes first. The Jetson checkout must have the same checker and protocol files. The copy below adds the new qualification tools to the existing checkout.

```bash
cd ~/Documents/IPC-Bridge
sh tools/sprint5/verify.sh
python3 tools/sprint5/qualification/test_analysis.py
scp -r tools/sprint5/qualification shrey@10.42.0.63:/home/shrey/IPC-Bridge/tools/sprint5/
```

Clean and build Release in CubeIDE. Confirm `-Os`, select the Release ELF explicitly, flash and run without breakpoints. Save the flash log. The recorder hashes the local ELF and checks one compile command. It cannot identify a binary already on the board. Close HTerm and other serial clients.

On the **Jetson** use the original production module for nominal runs. If a bench module is loaded, return to the original driver in a fresh, planned boot first.

```bash
cd ~/IPC-Bridge
lsmod | grep -q '^telem0_driver ' || sudo insmod ./kernel/telem0_driver.ko
readlink -e /sys/bus/spi/devices/spi0.1/driver
ls -l /dev/telem0
bash tools/sprint5/qualification/cs1.sh
```

Expect the driver path to end in `/telem0`. The final command recreates a candidate in a fresh home directory from the original board-specific CS0 test DTB. It checks the deployed CS1 image and bench hash without writing to /boot. A missing original image or hash mismatch leaves DTB reproduction open. Save the output and both image hashes. This recipe depends on the earlier test image and matching carrier. An independent from-stock deployment needs that baseline recipe too.

## 2. Nominal run

**Laptop terminal A** starts recording. Press Nucleo RESET once when prompted. Keep the recorder running.

```bash
cd ~/Documents/IPC-Bridge
bash tools/sprint5/qualification/record.sh
```

**Laptop terminal B** can watch the printed directory. Wait for two consecutive healthy IPC reports with advancing DONE, STATE 3, SV 1, V 1 and stable epoch. Check the magnetometer independently. Stop only this tail with Ctrl+C.

```bash
read -r -p 'Laptop evidence directory: ' out
tail -F "$out/uart.log" | grep --line-buffered -E 'S5 STATE|S5_IPC REAL|S5_DIAG'
```

**Jetson** runs one mode per experiment. Start with smoke. Replace the last argument for subsequent runs.

```bash
cd ~/IPC-Bridge
bash tools/sprint5/qualification/capture.sh smoke
```

| Mode | Frames after 128 warmup | Minimum in both clocks | Approximate reader time at 100 Hz |
| --- | ---: | ---: | ---: |
| smoke | 3,000 | 25 s | 30 s |
| t09 | 64,000 | 600 s | 10 min 40 s |
| hour | 380,000 | 3,600 s | 63 min 20 s |
| wrap | 460,000 | 4,321 s and observed rollover | 76 min 40 s |

Leave the Jetson command running. It may prompt for sudo again for the ending kernel snapshot. After completion wait at least 12 seconds, then stop terminal A with Ctrl+C. Record both printed paths. Use a new recording and fresh reset for each mode. Keep the laptop awake. Do not suspend the Jetson or run other readers.

**Laptop terminal A** collects the evidence. Enter the laptop path first and the Jetson path second. The script uses the lab address 10.42.0.63.

```bash
bash tools/sprint5/qualification/collect.sh
```

If a run fails, keep the partial files. Never combine different boots. The script expects one transfer per laptop directory. A retry of collection should use the same remote path.

### How to judge the evidence

- Require a successful checker exit, the exact record count, consecutive packet IDs, plausible sample intervals and an exact six-axis match for all shared UART packet snapshots. Analyze time modulo 2³² µs. The per-run firmware sequence is assumed to start at zero and stay below its own wrap.
- The offline comparison uses the first and last matched S5_TX records. In a clean interval, ARM minus BUSY excludes the current in-flight packet. The change must agree with DONE and the reader sequence difference. A callback can briefly clear BUSY before DONE updates. Investigate a rejected boundary rather than relaxing it. The checker rejects any gap, a stricter screen than the 99.9% delivery target. SKIP concerns sensor sequences.
- The sidecar samples IRQ and spi_sync counters approximately once per second around stable reads on the Jetson clock. It selects samples away from receipt edges. Require at least 600 s of interior coverage for long runs. Check that reader, IRQ and spi_sync deltas agree and investigate changing offsets. These are sampled observations. They cannot assign an exact IRQ to each packet or exclude every brief driver failure. Outer counts include warmup and process overhead.
- Inspect kernel logs for invalid magic, short transfers, SPI errors and FIFO warnings. An idle reader can fill the FIFO before or after a run. Review warnings against the capture window. The original driver lacks exact per-window drop and short-transfer counters. Missing evidence stays open. Save kernel logs separately if the ring buffer rotated.
- Check single-boot continuity, UART coverage, source skips, queue drops, sensor errors, magnetic overruns, stack margins, heap and drift throughout the full capture. Profile each long run for at least 45 usable seconds per delay and at least 30% idle in each phase. A successful profiler exit alone does not certify idle. Check the 25% stack target against [task allocations](rtos_timing.md). Record timestamps and the cause of any gap. Synthetic wrap tests do not count toward T15.
- Record both Git revisions, dirty files, actual flash identity, toolchain and DTB hashes. Review the generated SHA256SUMS. A revision mismatch or modified firmware needs reconciliation before publication.

## 3. Controlled T10 and T11 experiments

The [bench module](../../../tools/sprint5/qualification/bench/s5_bench.c) is an **optional experimental build** derived from the driver. It uses delayed work, separate SPI buffers and counters. It has not been built or tested on the Jetson here. Test only on a dedicated bench with matching kernel headers, after review of the module and the restart issue. Keep it out of normal startup and release builds. Do not run it with a production module, open reader, active unbind or independent power cycling.

Compile on the Jetson. Check vermagic against the running kernel. In a fresh controlled session where neither module is loaded, select the bench module only. Skip these steps if the system cannot be prepared in that state.

```bash
cd ~/IPC-Bridge
q=tools/sprint5/qualification
make -C "$q/bench"
uname -r
modinfo -F vermagic "$q/bench/s5_bench.ko"
lsmod | grep -E 'telem0_driver|s5_bench' || true
```

After checking the above, load once on the isolated bench.

```bash
test ! -d /sys/module/telem0_driver && test ! -d /sys/module/s5_bench && sudo insmod "$q/bench/s5_bench.ko"
cat /sys/module/s5_bench/parameters/stats
```

Use the laptop recorder and boot procedure from step 2. Wait for steady service. On the Jetson run `bash tools/sprint5/qualification/fault.sh t10`. For a separate experiment repeat the procedure with `t11`. No manual power interruption is involved.

| Mode | Test stimulus | Require |
| --- |-- -|---|
| t10 | Suppress scheduling for approximately 12 seconds starting on the next READY edge | paused rises, MCU sensor samples advance during the pause, DONE plateaus, TO and RST increase, then DONE resumes within one MCU boot |
| t11 | Hold one delayed work item pending for one second, then discard it without clocking an obsolete request | coalesced rises, stale_work increases by one and subsequent packets recover |

These tests measure the instrumented path. They cannot establish spontaneous coalescing on the original driver. The previous T11 slow-reader test exercised FIFO pressure independently. The existing driver cannot be tested for host absence by stopping a reader.

Keep the laptop running 12 seconds after the recovered check. Stop with Ctrl+C. On the laptop copy the corresponding fault directory and run the review.

```bash
read -r -p 'Laptop evidence directory: ' out
read -r -p 'Jetson fault directory: ' remote
mkdir "$out/jetson" &&
scp "shrey@10.42.0.63:${remote:?}/*" "$out/jetson/" &&
python3 tools/sprint5/qualification/recovery.py "$out"
```

Check both baseline and recovered overlaps and the 2,000 consecutive recovered packets. Inspect the full UART segment during the fault, IRQ counters, boot identity and kernel logs. For the shorter injection, the reporting cadence may miss the plateau. Preserve a short capture if a new boot is detected. The recorder exits before writing a second boot banner. Save the terminal transcript as well. A prior unexplained reboot cannot be diagnosed from a successful rerun alone. Use a later planned clean boot to restore normal operation.

## 4. Replay, accuracy and CI

For T12 replay the six-axis CSV with `sh tools/sprint5/fusion.sh "$out/jetson/stream.csv" > "$out/replay.csv"`. Use the nominal capture. It lacks magnetic observations and several firmware flags. Preserve the replay summary and report drift separately from filter disagreement.

For T13 the suspended IMU allows a consistency check only. For accuracy, secure it in a nonmagnetic fixture with a measured starting pose and independent angle reference. Hold a known rotation about each initial sensor axis separately, include positive and negative steps, settle and return to zero. Use the same relative ZYX convention as the estimator. Record at least five valid snapshots per hold. For a measured +10° roll and 0° pitch, replace the sample times below with actual elapsed_ms bounds.

```bash
python3 tools/sprint5/qualification/reference.py "$out/attitude.csv" 90000 110000 10 0
```

Report signed mean, RMSE and peak absolute error per hold. Check the provisional 2° static roll/pitch target after calibration. Include yaw only with a calibrated field and independent heading reference. Without a fixture, mark accuracy deferred and seek explicit scope approval. For T14 archive the UART plot and CSV with gap markers.

For T16 push the reviewed workflow and tools together. Check the Sprint 5 qualification job on the exact PR commit and merged main. It runs host tests and a separate headless -Os build with ELF, BIN, MAP, compiler version and hashes. A CI ELF may differ from CubeIDE. Retain both build identities and repeat the target tests if the deployed build changes. No workflow here publishes a release or changes a device tree.

Record T05 separately. Linux FIFO pressure does not force the STM32 ordered queue to overflow. Follow the [validation plan](validation_plan.md) for remaining checks and record any explicit scope changes before tagging.
