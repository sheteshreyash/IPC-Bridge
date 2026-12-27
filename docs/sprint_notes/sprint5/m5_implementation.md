# IPC-Bridge Sprint 5 | M5 UART attitude visualization

M5 provides live relative roll, pitch and yaw plots, a decoded CSV and an optional raw UART log. Both estimators share one firmware snapshot. The STM32 sends diagnostic text over USART3 at 115200 baud. Jetson SPI1 telemetry retains its 36-byte M3 ABI.

## Data contract

`Core/Src/sprint5_app.c` reads the latest snapshot. `Core/Inc/s5_format.h` formats an S5_ATT version 1 line. `tools/sprint5/attitude.py` checks the version, 24 integer fields and validity flags. Each CSV row adds elapsed_ms and gap ahead of the payload.

| CSV fields | Meaning |
| --- | --- |
| elapsed_ms, gap | Elapsed MCU time from first decoded sample and a line-break marker |
| frame, seq, ms, epoch | Diagnostic frame number, acquisition sequence, MCU milliseconds and reference generation |
| mahony_valid, eskf_valid | Per-filter output validity |
| mr_md, mp_md, my_md | Mahony relative roll, pitch and yaw in millidegrees |
| er_md, ep_md, ey_md | ESKF relative roll, pitch and yaw in millidegrees |
| bx_mdps, by_mdps, bz_mdps | Estimated residual gyro bias in millidegrees per second |
| mag_valid, mx_nt, my_nt, mz_nt | Magnetic sample validity and vector in nanotesla |
| acc_used, mag_used | ESKF correction flags for the snapshot |
| acc_reject, mag_reject, eskf_errors | ESKF rejection and numerical error counters |

The diagnostic frame advances less frequently than the approximately 100 Hz sensor sequence. A jump in seq between UART lines is expected. Inspect frame for missing diagnostic records and the firmware GAP and QDROP counters for fusion or queue loss. Invalid estimates are omitted from the plot. Epoch changes break the line. Yaw can wrap at ±180°.

## Live capture on Ubuntu

Close HTerm and other readers of the same port. Install python3-serial, python3-matplotlib and python3-tk. Run in a graphical desktop terminal. The system interpreter with -s avoids user-site package conflicts. The plotting child uses TkAgg and follows the flushed CSV. It displays a rolling buffer of 300 points including gap markers.

```bash
cd ~/Documents/IPC-Bridge
mkdir -p ~/s5-evidence
run=$(mktemp -d "$HOME/s5-evidence/m5-XXXXXXXX")
echo "$run"
/usr/bin/python3 -s tools/sprint5/attitude.py --port /dev/ttyACM0 --plot \
    --csv "$run/attitude.csv" --raw "$run/uart.log"
```

The --plot flag opens the graph. Closing the graph leaves the recorder running. Press Ctrl+C in the recording terminal to finish. Existing output paths are protected against overwrite. Use a fresh run directory for every attempt. To avoid crossing a reboot, start after reset or use the updated reader's --wait-boot option before pressing RESET once.

## Offline replay

Use the same terminal after capture. Choose new filenames for each replay.

```bash
/usr/bin/python3 -s tools/sprint5/attitude.py --log "$run/uart.log" \
    --csv "$run/replay.csv" --png "$run/attitude.png"
cmp "$run/attitude.csv" "$run/replay.csv"
sh tools/sprint5/verify.sh
```

For interactive replay replace --png and its filename with --plot. Keep the raw log for health, performance, sensor diagnostics and SPI counters. The attitude CSV alone cannot establish delivery to Linux.

## Validation and M6 compatibility

M5 run 03 produced 783 decoded snapshots, 751 valid pairs and one interval of missing UART frames. The remaining invalid pairs occurred during startup and reference recovery. Live plotting was demonstrated separately. Magnetic updates were unavailable in that capture. The [M6 Release run](m6_implementation.md) recorded 939 magnetic corrections.

The M6 profile changes the debug task delay from 200 to 1000 ms after 60 seconds of valid acquisition. The updated reader recognizes the M6 banner or DELAY_MS telemetry and allows up to 1500 ms between reports while still checking frame continuity and epochs. The original 500 ms threshold marked 59 ordinary slow intervals in M6 run 01. The jump from frame 84 to 173 remains a real capture gap. A missing interval cannot be reconstructed by replay.

For a complete M6 comparison, start with --wait-boot and --plot, press RESET once when prompted, keep the Jetson load constant and record until both phases have at least 45 usable seconds. Run `python3 tools/sprint5/s5_profile.py "$run/uart.log"`. Each delay needs at least 45 usable seconds. Repeat from boot if the fast phase is short.
