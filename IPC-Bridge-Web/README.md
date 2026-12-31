# IPC Bridge · Motion console

**Run one telemetry service on the Jetson Nano.** Let it own `/dev/telem0` and send the six measured channels to every browser. The STM32 firmware, SPI transfer, kernel driver and existing captures stay unchanged.

[Open the offline demo](dashboard/index.html) · [Project review](review.md) · [File inventory](file-review.csv) · [Original report](../docs/sprint_notes/sprint6/sprint6.md)

## Try the console on the laptop

Open [dashboard/index.html](dashboard/index.html) in a browser with the two adjacent CSS and JS files in place. A file opened from disk always displays **Synthetic demo**. No installation is needed.

Drag the board to orbit the camera. The arrow represents specific force in sensor coordinates. Click a trace to freeze both plots at that sample. Move the slider to inspect the original signed integers, toggle any axis, change the time window, then export the window as CSV. Resume jumps to the newest samples. Packet counts keep running while plots are frozen.

For your own data, run the following from the repository root and open [http://127.0.0.1:8080](http://127.0.0.1:8080). Press Ctrl+C before starting a different mode. The service uses Python 3.6+ on Linux and only its standard library.

```bash
cd IPC-Bridge-Web/dashboard
python3 server.py --replay "$HOME/s5-evidence/m6-release-Os-dvbr8Yx0/jetson/release-test.csv"
```

For the most informative demonstration, replay the original FIFO pressure test. Select **30 s** and inspect the break between IDs 43580 and 43768. The player excludes rows labelled `warmup`, respects host receipt timing, and holds the final view after the file ends. A stale indicator during the recorded pause is expected. Restart the command to replay it.

```bash
python3 server.py --replay "$HOME/s5-evidence/m6-t11-qnu6fNOO/jetson/pressure.csv"
```

Use `python3 server.py --demo` to try the web transport with generated data. The server never silently switches from hardware to simulation.

## Connect the Jetson Nano

These steps assume your working Sprint 5 setup. The example address `shrey@10.42.0.63` comes from [M6](../docs/sprint_notes/sprint5/m6_implementation.md). Check `hostname -I` on the Jetson and substitute the current reachable address and login.

**1. Verify the existing link on the Jetson.** Use the [Sprint 5 hardware guide](../docs/sprint_notes/sprint5/hardware_setup.md). Your bench used physical pin 26 for CS1, pin 31 for GPIO200, and a board-specific DTB outside Git. The bundled Sprint 3 overlay selects CS0. Do not change the working device tree or unload the active driver for this dashboard. The unresolved power-sequencing issue in your guide still applies.

```bash
hostname -I
readlink -e /sys/bus/spi/devices/spi0.1/driver
ls -l /dev/telem0
grep telem /proc/interrupts
sleep 2
grep telem /proc/interrupts
```

Expect `/sys/bus/spi/drivers/telem0`, a character device and roughly 200 additional interrupts over two seconds once calibrated. From the existing laptop UART recorder, confirm `STATE:3`, `SV:1`, `S5_IPC REAL` and increasing `DONE`. The packet itself has no source-mode flag. Stop other readers of `/dev/telem0`, including the C++ reader and capture scripts. The USB recorder can keep running.

**2. Copy the dashboard only.** From the repository root on the laptop, use an empty destination for the first copy. The original repo and the local capture files are excluded.

```bash
scp -r IPC-Bridge-Web/dashboard shrey@10.42.0.63:~/ipc-console
```

**3. Start the reader on the Jetson** as the normal account. Check read access first. If your bench uses root-only device permissions, grant this account read access to this device through your device access policy. For example, with Linux ACL tools available, `sudo setfacl -m "u:$(id -un):r" /dev/telem0` grants access on the current device node. If newly added for this test, remove that entry afterwards with `sudo setfacl -x "u:$(id -un)" /dev/telem0`. Keep the HTTP process unprivileged.

```bash
cd ~/ipc-console
python3 -B -m unittest -v
test -r /dev/telem0 && python3 server.py --live
```

**4. View from your laptop.** In a separate laptop terminal, keep this [SSH local forward](https://man.openbsd.org/ssh.1#L) open. Visit [http://127.0.0.1:8080](http://127.0.0.1:8080) on the laptop. If local port 8080 is in use, change only the first port to 8081 and browse to that port.

```bash
ssh -N -o ExitOnForwardFailure=yes -L 127.0.0.1:8080:127.0.0.1:8080 shrey@10.42.0.63
```

**Direct IP option for an isolated, trusted bench network.** Stop the previous server and run this single instance on the Jetson. Open [http://10.42.0.63:8080](http://10.42.0.63:8080) on the phone or laptop with network access to that address. The interface must belong to the Jetson. Check that your network permits the connection.

```bash
cd ~/ipc-console
python3 server.py --live --bind 10.42.0.63
```

This bench server has no login or TLS. Anyone able to reach the port can read the stream. Keep it off the public Internet. For remote demos, use SSH or an authenticated private network. Python gives a [production-use warning for the HTTP server](https://docs.python.org/3/library/http.server.html).

## How the integration works

```mermaid
flowchart LR
    A[MPU9250] -->|SPI3| B[STM32H753ZI]
    B -->|SPI1 plus READY| C[Jetson driver]
    C -->|36 bytes| D[One Python reader]
    D --> E[3200 sample history]
    E -->|SSE batches| F[Laptop browser]
    E -->|SSE batches| G[Phone browser]
    B -->|USB UART| H[Existing attitude recorder]
```

- [server.py](dashboard/server.py) reads one complete frame after readiness. Its reader thread continuously drains the shared FIFO even without viewers. An advisory lock discourages duplicate dashboard processes. Legacy readers ignore it. Running a checker at the same time will split the stream.
- [Server-sent events](https://developer.mozilla.org/en-US/docs/Web/API/Server-sent_events/Using_server-sent_events) carry one-way updates over `GET /events`. Each viewer receives batches about every 50 ms while packets arrive, typically five samples per update at 100 Hz. All display controls run locally. Browser writes never hold the reader lock. There is no hardware control API.
- The bounded history holds 3,200 samples, about 32 s at the target rate. Reconnecting or slow viewers can receive a fresh history snapshot. [app.js](dashboard/app.js) draws up to 30 s and exports only the visible interval with the [original checker](../tools/sprint5/check_real.py) columns. Export preserves `host_ns` as decimal text and integer axes. This is a rolling viewer. Use the existing qualification tools separately for complete, audited runs.
- The first 128 hardware frames are excluded as in M6. First check that no other reader is active if the missing count rises. A stale device holds its last sample and shows a warning after one second without new packets. Transport disconnects show a separate warning. A malformed packet, dummy match or read error stops acquisition and reports an error. Investigate before restarting.
- **MCU rate** uses up to 200 recent consecutive intervals on the MCU clock. Sequence gaps and suspect time jumps break the curves. A duplicate, backwards counter or suspect interval increments discontinuities. A backwards/reset-like jump gets a visual separator of one nominal interval. A valid modulo wrap preserves continuity. Start a new session after a known reboot. Some resets are ambiguous without a boot ID.
- **Missing IDs** counts absent armed-transfer numbers between valid forward observations. That cannot isolate a FIFO drop, sensor skip, timeout or competing reader. A clock wrap is normal every 4,294.967296 seconds. Host receipt age measures reader freshness. One-way device-to-screen latency remains unmeasured.

## First bench demonstration

1. Run `--demo` on the Jetson first. Verify that the page is accessible through the chosen route. Stop it, then switch to `--live`. Check the device badge and the warmup countdown.
2. Let the IMU rest. Expect a force magnitude near 1 g and small rates. Gently tilt the sensor and inspect the signed axes. The suspended board may show negative Z. Keep the cables and mount undisturbed.
3. Open a second tab. Pause one view for at least three seconds. The other should continue and the session counters should advance in both. Inspect any gaps. Resume, export a window and compare one `seq,ts_us` pair with the corresponding UART `S5_TX SEQ,US` and its six integers.
4. For a baseline comparison, stop the server, then run [the M6 checks](../docs/sprint_notes/sprint5/m6_implementation.md) alone. Before making performance claims, measure Jetson CPU and memory and repeat the two-viewer test over a full timestamp rollover. Record any missing IDs or restarts.

## Next iteration

**Add true attitude as a second source.** Keep ST-LINK connected to the laptop. Extend a laptop-side viewer to consume the existing [attitude recorder](../tools/sprint5/attitude.py) CSV while receiving Jetson events through the tunnel. Display two relative pose models, a Mahony/ESKF selector and wrapped angular differences. Use the [S5_ATT v1 contract](../docs/sprint_notes/sprint5/m5_implementation.md). Respect each validity bit, break on frame gaps or epoch changes, and show the age of each snapshot. Attitude arrives much less often than SPI data. Its acquisition sequence differs from the SPI arm counter. Use MCU time within the same boot and use `S5_TX` to cross-check packet identity. Never infer absolute heading from this packet.

**Make transport failures explainable.** Add read-only IRQ, scheduled work, SPI error, short-transfer, bad-magic and FIFO-drop counters to a separately reviewed driver revision. Compare them with UART `ARM`, `DONE`, `SKIP`, `TO` and `QDROP` over matched windows. Keep the [experimental module](../tools/sprint5/qualification/bench/s5_bench.c) out of regular demonstrations.

**For a Jetson-only attitude display**, define a separately versioned transport carrying boot ID, acquisition ID, timestamps, quaternion, validity bits, epoch and integrity check. Update and test both endpoints together. Preserve the working 36-byte ABI for existing applications.
