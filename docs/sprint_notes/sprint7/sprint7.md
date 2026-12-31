# Sprint 7 · 3D IMU orientation viewer

[Project home](../../../README.md) · [Open the offline demo](../../../IPC-Bridge-Web/dashboard/index.html) · [Source](../../../IPC-Bridge-Web/dashboard/) · [Sprint 6 evidence](../sprint6/results.md) · [Synthetic video](../../../IPC-Bridge-3D-demo.mp4) · [Integration review](../../../IPC-Bridge-Web/review.md)

**Goal** — Rotate a suspended IMU and see its orientation on a laptop or phone. The Jetson estimates rotation from the six motion channels and serves a 3D visualization over the local network. The browser renders the geometry. No additional serial cable or change to the STM32 firmware is required.

![Blue GY-92 breakout with sensor axes and three relative angles](preview.png)

*This earlier synthetic preview shows the original relative readout. The current readout follows the frame selector. Validation with the Jetson and physical board is pending.*

## Match the sensor on your bench

- **Board** is the default model. Its blue PCB, two mounting holes, header, pads, components and markings approximate the breakout visible in the [IMU wiring photo](../../../hardware/wiring/gy92-nucleoh753zi-connection.jpeg) and [combined setup](../../../hardware/wiring/gy92-nucleoh753zi-jetsonnano-connection.png). The photos do not resolve exact dimensions, component placement, pin order or chip alignment. Treat the artwork as illustrative. Use the [wiring guide](../sprint5/hardware_setup.md) for actual connections.
- **Cube** shows a simple coordinate solid. **XYZ** toggles the sensor axes in red, mint and blue. Dashed segments point away from the camera. If WebGL is unavailable the viewer renders a rotating wireframe cube.
- **Gravity** preserves the estimated tilt, including an inverted start. Yaw uses a local horizontal direction set during initialization. **Relative zero** measures rotation from the saved pose. The numbers, traces and 3D view use the same selected frame. Only the relative angles should become zero at lock. Changing the view also recalculates the visible history.
- **Base** represents a rigid mounting plate. The red arrow points toward its front (+X). Set the top and front directions using the [mounting check](#check-a-rigid-mount). Board and Cube always use the IMU axes.
- **Drag** or use the arrow keys on the model to match the viewing direction. **Reset view** restores the camera without changing the sensor reference. Start with the header toward you. Gently lift the header edge and then a side edge. If the model rotates about the wrong board edge, change **PCB offset** in 90° steps. This rotates the artwork about sensor Z without changing the measured axes or the cube. The default assumes component side +Z and the long header parallel to X. Check the printed axis arrows against the hardware before claiming a physical match.
- **What can match** — The IMU supplies rotation estimates. The six-axis stream does not establish absolute heading, the position of the board in the room or the shapes of its wires. The model stays centered. Move the sensor through a rotation to demonstrate motion. A straight lift alone should not move the model upwards.

## Check a rigid mount

![Synthetic rendering of the base plate with a red arrow marking the front](base.png)

*The plate is schematic. Mark the same front edge on your support.*

The IMU must be fixed to the same plate as the Nucleo and Jetson for all three to share a rotation. A sensor hanging from jumper wires can swing independently. In that case use **Board** to follow the sensor, or fasten it to the plate before using **Base**. Moving the Nucleo alone cannot be detected by a stationary IMU.

1. Mark the plate's front edge. In **Base → Gravity**, choose which signed IMU axis points out of the plate's top and which points toward the marked edge. These settings describe the physical mounting and stay the same while turning the plate. The defaults assume IMU +Z points out of the top and +X toward the front.
2. With the plate level and quiet, expand **Motion channels & force vector**. The axis reading roughly +1 g identifies the top. For example, a reading near −1000 mg on Z means choose −Z. If several axes share gravity significantly, the mounting may be oblique. The selectors cover the 24 perpendicular axis arrangements only.
3. Identify the front from the sensor markings or by gently raising the marked edge and holding it still. The forward axis should gain positive specific force. If Y becomes negative while Z remains dominant, choose −Y for front. At level, verify that the plate is top-up and roll and pitch are close to zero. An offset in local yaw is expected for a rotated mounting.
4. Wait for **Reference locked**. In **Relative zero**, lift the front and check for negative pitch, then return level. Lift the left edge (+Y when facing forward) and check for positive roll. A counterclockwise turn viewed from above should increase yaw through a small positive angle. Check with a known angle block or a marked quarter turn. Bring the plate back to the marks and record the residual, then repeat after several minutes to assess drift. Keep cable slack throughout.

The browser applies the fixed base-to-sensor rotation to both the current and saved sensor quaternions. This preserves physical tilt even if the support starts on a slope. The selectors are local to each viewer. Check them when opening another browser. **PCB offset** rotates the illustration only. Raw diagnostics and CSV always use sensor coordinates. At vertical pitch, roll and yaw are coupled. The viewer chooses zero roll at the singularity and keeps the 3D quaternion continuous.

## What runs where

| Component | Responsibility |
| --- | --- |
| GY-92 and STM32H753ZI | Existing Sprint 5 FreeRTOS firmware reads the MPU9250, estimates startup gyro bias and publishes the six signed motion channels. Its own Mahony and ESKF estimates remain on UART. |
| Linux kernel | The existing driver clocks the CS1 transaction after READY and enqueues the 36-byte frame. |
| Jetson userspace | [server.py](../../../IPC-Bridge-Web/dashboard/server.py) drains the shared FIFO. [pose.c](../../../IPC-Bridge-Web/dashboard/pose.c) runs your existing [Mahony-style C observer](../../../firmware/stm32/cubeide_projects/sprint5-realtime-integration/Core/Src/attitude_estimator.c) natively on the Jetson with six-axis input. |
| Laptop or phone | [The viewer](../../../IPC-Bridge-Web/dashboard/viewer.js) rotates the [WebGL geometry](../../../IPC-Bridge-Web/dashboard/model.js) using quaternions. It also displays reference state, raw measurements and continuity counters. All browsers share one estimate. Pausing or scrubbing a view has no effect on acquisition. |

IPC Bridge is the whole system. The STM32 program is its firmware. The Linux driver and web service are separate software components. Sprint 7 adds a Linux application and reuses the observer source. No reflash, kernel change or SPI change is needed with the working Sprint 5 setup.

The Jetson does **not** receive either of the MCU's fused angles in the [SPI packet](../sprint5/ipc_contract.md). It sees rounded acceleration and bias-corrected angular velocity. Its estimate has its own zero and may diverge from the STM32 estimates. This is one IMU with several possible estimators.

## Try it without hardware

Open the local file `IPC-Bridge-Web/dashboard/index.html` in a browser. File mode animates a known synthetic trajectory directly. It does not test the estimator. For the full pipeline use the commands below from the repository root on Linux with Python 3.6+, Make and a C11 compiler.

```bash
cd IPC-Bridge-Web/dashboard
make test
python3 server.py --demo
```

Visit [http://127.0.0.1:8080](http://127.0.0.1:8080). Server demo mode passes simulated measurements through the C observer and uses a two-second hold. Stop with Ctrl+C before trying another mode.

Replay an existing Jetson recording from the same directory. Choose a 10-second hold to see a lock during the two-minute Release capture. Remove that option to exercise the default 90-second policy.

```bash
python3 server.py --replay "$HOME/s5-evidence/m6-release-Os-dvbr8Yx0/jetson/release-test.csv" --settle-seconds 10
```

The [archived Release example](release-replay.png) used the earlier relative readout and was rendered offscreen from the final sample of the 12,000-packet recording with the 90-second setting. It shows the reverse of the tilted breakout even though the three relative angles are close to zero. The provisional badge reflects the incomplete stationary hold. It is a reconstruction from the SPI data, without a camera measurement of the pose.

## Deploy the viewer on the Jetson

**1. Update the existing clone on the Jetson.** First make sure the laptop changes you want are on GitHub's `Sprint-7` branch. In the Jetson terminal start at the repository root, using the actual clone path. Inspect `git status` and preserve any local edits before switching branches.

```bash
cd ~/IPC-Bridge
git status --short --branch
git fetch origin
git checkout Sprint-7
git merge --ff-only origin/Sprint-7
git log -1 --oneline
```

The first checkout normally creates the local branch from `origin/Sprint-7`. If fast-forward fails, stop and inspect the branch history. No archive transfer is needed.

**2. Build on the Jetson.** The native library must match the Jetson CPU. Rebuild it in the clone with Make and a C11 compiler. Node.js is optional.

```bash
cd IPC-Bridge-Web/dashboard
make test
```

**3. Check the existing transport.** Review the [CS1 guide](../sprint5/hardware_setup.md) before deployment. The older bundled CS0 overlay targets another chip select. Preserve the tested power arrangement. The independent power-cycling issue from Sprint 6 remains unresolved.

```bash
hostname -I
readlink -e /sys/bus/spi/devices/spi0.1/driver
ls -l /dev/telem0
grep telem /proc/interrupts
sleep 2
grep telem /proc/interrupts
```

Expect a path ending in `/telem0` and about 200 additional IRQs in two seconds after startup. Check `S5_IPC REAL` on the existing UART log when available. The original packet lacks a source-mode flag. Stop the C++ reader, other dashboard instances and any live checkers first. All opens compete for one queue. A startup advisory lock only helps with other cooperating processes.

Use a normal account with read access to the device. If access is restricted, use your bench's device group or a temporary read ACL for this account. Where Linux ACL tools are available, `sudo setfacl -m "u:$(id -un):r" /dev/telem0` grants access on the current node. If newly added for this test, remove it afterwards using `sudo setfacl -x "u:$(id -un)" /dev/telem0`. Keep the HTTP service unprivileged.

**4. Start one server.** For a private laptop session, run this on the Jetson in the dashboard directory.

```bash
python3 server.py --live
```

On the laptop, start an [SSH local forward](https://man.openbsd.org/ssh.1#L) and visit [http://127.0.0.1:8080](http://127.0.0.1:8080).

```bash
ssh -N -o ExitOnForwardFailure=yes -L 127.0.0.1:8080:127.0.0.1:8080 shrey@10.42.0.63
```

For a phone and laptop on an isolated, trusted network, stop the loopback server and start a single instance bound to the Jetson's current LAN address. The example uses the default 90-second quiet hold. Substitute the reachable address from `hostname -I`.

```bash
python3 server.py --live --bind 10.42.0.63
```

Open [http://10.42.0.63:8080](http://10.42.0.63:8080) from the same network. Anyone who can reach that port can see telemetry. The [Python HTTP server](https://docs.python.org/3/library/http.server.html) has no authentication or TLS here. Keep it off the public Internet.

## Minimal setup and automatic reference

1. Put the sensor breakout on a small rigid, nonconductive support. Leave slack in the wires and secure the cable bundle to the support so the leads do not tug the IMU. Mark the sensor's X direction. Leave the Nucleo and Jetson in place. A tilted or inverted starting pose is allowed.
2. Let the existing firmware finish its three-second warmup and 500 accepted stationary gyro samples. At 100 Hz the latter takes at least about five seconds. The original STM32 estimator separately collects 50 samples. Jetson startup excludes 128 frames to clear possible backlog. The Jetson timer only counts accepted stream time.
3. The first quiet second gives a provisional pose. Roll, pitch and yaw can already move. A quiet interval restarts if the sensor moves before lock. Leave it still until **Reference locked**. At the default 90 seconds the Jetson stores the current quaternion once as the relative zero. The reference number changes. The hold is configurable from 1 to 600 seconds. Ten seconds is a practical first demo setting.
4. Lift or gently turn the sensor support. Select **Relative zero** to measure motion from the saved pose or **Gravity** for tilt relative to vertical. Resting in a different pose does not erase the rotation. For a deliberate new zero, restart the server with the sensor still. Refreshing the browser leaves the shared state unchanged.

**What this establishes.** The observer applies rotations relative to the stored quaternion, then extracts right-handed ZYX Euler angles. It preserves the IMU's physical axes. The browser rotates the model directly with the sensor-to-world quaternion or the relative quaternion, independent of Euler angle display. The initial heading is local. Mounted at an angle, a physical turn about gravity can affect multiple relative angles. Large acceleration can disturb tilt. Euler roll and yaw become ambiguous near ±90° pitch.

A single rest pose sets a useful zero and allows the existing startup bias estimate. It cannot identify contact with a surface, accelerometer scale and offset on all axes, magnetic interference or true north. The Jetson does not subtract the startup gyro bias again. Without magnetic corrections yaw can drift. A longer wait does not solve that. See [Analog Devices on inclination sensing](https://www.analog.com/en/resources/app-notes/2020/07/22/16/49/an-1057.html) and [VectorNav on attitude estimation](https://www.vectornav.com/resources/inertial-navigation-primer/theory-of-operation/theory-ahrs).

**Provisional engineering thresholds.** The timer accepts magnitude between 0.94 and 1.06 g, gyro magnitude up to 1.5°/s, vector change at most 0.035 g from the first accepted sample, and time-weighted mean gyro vector magnitude at most 0.12°/s in each complete one-second block. Slow rotation can slip through. If the timer repeatedly resets, check cable tension and vibration before relaxing limits. To validate the threshold, record quiet and deliberately moving windows on the actual mounting.

## Loss handling and data contract

- A missing transfer ID, duplicate, backwards jump, bad interval or more than one second between host reads segments the estimate. Require a fresh still reference after that. MCU deltas are unsigned modulo 2³² in microseconds. Normal wrap does not reset the pose. The dashboard accepts integer millisecond deltas from 2 through 20 ms. There is no boot ID in the ABI. Restart the session after known reboots.
- After a second without data the live angles are hidden. A disconnected browser also hides the live pose. Paused samples and completed replays remain explicitly marked. A malformed packet, out-of-range axis or known dummy pattern stops the reader and displays an error.
- `GET /events` batches the original samples and pose results roughly every 50 ms via [server-sent events](https://developer.mozilla.org/en-US/docs/Web/API/Server-sent_events/Using_server-sent_events). The rolling buffer holds 3,200 samples. Rows contain `[elapsed_ms, break, host_ns_string, seq, ts_us, ax_mg, ay_mg, az_mg, gx_mdps, gy_mdps, gz_mdps, pose]`. Pose is `[state, quiet_ms, reference_number, angles, rotations]`. Rotations is null while invalid and otherwise contains the sensor-to-world quaternion followed by the reference quaternion, each in `[w,x,y,z]` order. For the relative view the browser uses `conjugate(reference) × current`. Between updates it interpolates across the short rotation path for up to 45 ms. Reference changes and scrubbing snap to the new pose. This extension is confined to the web stream. States 0, 1 and 2 mean waiting, provisional and locked. The transmitted angles are null or three relative values in degrees in roll, pitch, yaw order. The viewer derives the selected angles from the quaternions.
- Expand **Motion channels & force vector** for individual axis toggles. Pause to scrub the 3D model, angles and raw channels together. CSV export preserves the nine original input fields in the visible window. Replaying that window starts a fresh estimator. It cannot restore a reference established before the window. Use the original qualification tools separately for full recordings.

## Checks and evidence

The nine Python tests cover signed decoding, wraps, gaps, bounded history, CSV playback, HTTP handlers, inverted startup, long holds, motion rejection and a known 30-second synthetic rotation. A local JavaScript test checks all 24 axis-aligned mounts, the two frames, vertical pitch and presentation state with simulated DOM and WebGL calls. The shader programs were also compiled and the board, cube and base rendered offscreen with OpenGL ES. These host checks do not exercise a live browser connection. Run `node test_viewer.cjs` from the dashboard directory when Node is available. Node is optional for deployment.

| Existing recording | Rows processed | Best continuous hold up to lock | Observed behavior with the default |
| --- | ---: | ---: | --- |
| Earlier Debug T09 | 64,000 | 90 s | First lock at 389.807 s |
| Release | 12,000 | 39.128 s | Provisional throughout after startup |
| T10 recovery | 2,000 | 6.391 s | Provisional after settling |
| T11 pressure | 1,314 | 3.671 s | Reader interruption and 187 missing IDs, then a new estimate |

These are offline results on the archived bench CSVs. The recordings describe a suspended sensor and provide no surface-contact ground truth. With a 10-second hold, the first lock occurred at 11.214 s in Debug and 59.735 s in Release. A host simulation of a known motion stayed within 0.5° per displayed angle for the test trajectory. That result exercises the mathematics and units only. No measured physical angle accuracy or flight suitability follows from it.

### Remaining bench checks

- Confirm live display on the Nano, simultaneous laptop and phone, and source badge. Pause one browser for three seconds while the other continues. Check for new sequence gaps and record CPU, memory and rate over a full rollover.
- Test one deliberate movement before lock and one long rest after lock. Record the actual time to lock. Try each sensor axis separately, returning to the marked starting pose. Measure stationary yaw drift over 60 seconds and record return-to-zero error. For angle accuracy use an independent measured fixture.
- Check stale and recovery behavior using T11 replay. Keep the previous fault and power observations open. No live cable changes are required.

## Show the work in 45 seconds

Frame the actual hanging sensor beside the model and match the visible header edge by orbiting the camera. Once locked, lift one edge, return, then lift the adjacent edge. Switch briefly to the XYZ cube and back to the board while moving it. Show the laptop and phone receiving the same rotation. Pause one viewer while the other keeps updating. Close on the original six integers and the SPI sequence number. Keep the source badge visible and label any simulated or replayed footage.

A caption for the prototype stage:

> What should a 3D sensor model show when the real board starts upside down and the angles all read zero? I built two views of the same estimate. One keeps the tilt relative to gravity. The other shows rotation from a saved starting pose. The data path runs from my STM32H753ZI firmware through a Linux SPI driver to the Jetson Nano. I reused my C observer on Linux and sent quaternions to the browser. This clip uses synthetic measurements. My next check is a side-by-side comparison with the suspended IMU, including yaw drift when I bring it back to its starting pose.

## When to change firmware

If the next requirement is to show **the STM32's own Mahony and ESKF outputs** with magnetic updates, plan a separate versioned transfer. Include a boot identifier, acquisition ID, timestamp, reference epoch, validity bits, both relative quaternions and an integrity check. Update both SPI endpoints and test compatibility before changing transfer length. Keep the original endpoint available. The existing [USB attitude recorder](../sprint5/m5_implementation.md) can serve as an independent comparison during development, without adding another connection to the Jetson.
