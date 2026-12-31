# IPC Bridge · 3D IMU viewer

[Project home](../README.md) · [Sprint 7 setup and calibration](../docs/sprint_notes/sprint7/sprint7.md) · [Synthetic video](../IPC-Bridge-3D-demo.mp4) · [Integration review](review.md) · [Sprint 6 file inventory](file-review.csv)

The Jetson reads the six motion channels from `/dev/telem0` and estimates orientation with the project's C observer. A laptop or phone displays a rotating GY-92 breakout, a rigid base, an XYZ cube and synchronized traces. One process reads the device for all browsers. The original SPI packet, STM32 firmware and Linux driver stay unchanged.

![Synthetic board preview](../docs/sprint_notes/sprint7/preview.png)

## Try the viewer

Open [dashboard/index.html](dashboard/index.html) locally for a synthetic animation. To exercise the C estimator and event stream on Linux, run these commands from the repository root with Python 3.6+, Make and a C11 compiler.

```sh
cd IPC-Bridge-Web/dashboard
make test
python3 server.py --demo
```

Open [the local viewer](http://127.0.0.1:8080). Drag the model to orbit the camera or toggle XYZ. Use **Board** for the IMU or **Base** for a [rigidly mounted assembly](../docs/sprint_notes/sprint7/sprint7.md#check-a-rigid-mount). **Gravity** preserves the estimated tilt at startup. **Relative zero** shows motion since the quiet hold. The demo uses two seconds. Live mode defaults to 90 seconds.

Pause a trace to inspect the signed integers, scrub the timeline or export the visible window as CSV. Other viewers and the server keep running. Press Ctrl+C in the terminal before changing modes.

## Replay a bench capture

From the same dashboard directory, supply a CSV recorded by the [Sprint 5 checker](../tools/sprint5/check_real.py). The captures live outside Git. For example, use the original FIFO pressure run if available.

```sh
python3 server.py --replay "$HOME/s5-evidence/m6-t11-qnu6fNOO/jetson/pressure.csv"
```

Select **30 s** and look for the gap between IDs 43580 and 43768. The player skips warmup rows. A stale indication during the recorded pause is expected. The missing count describes absent transfer IDs. It cannot identify the cause of a loss.

## Run on the Jetson

Follow the [deployment steps](../docs/sprint_notes/sprint7/sprint7.md#deploy-the-viewer-on-the-jetson) to update the existing Jetson Git clone, compile locally and choose SSH or a trusted LAN. Stop competing readers before starting live mode. The server defaults to loopback and has no login or TLS.

## Implementation

| Path | Purpose |
| --- | --- |
| [server.py](dashboard/server.py) | Decode 36-byte packets, handle replay and stream batches to browsers |
| [pose.c](dashboard/pose.c) | Run the [shared observer](../firmware/stm32/cubeide_projects/sprint5-realtime-integration/Core/Src/attitude_estimator.c) and establish a stationary reference |
| [app.js](dashboard/app.js) | Manage traces, counters, pause and CSV export |
| [viewer.js](dashboard/viewer.js) and [model.js](dashboard/model.js) | Interpolate rotations and render the board, axes and cube |
| [Makefile](dashboard/Makefile) | Build the native library, run Python checks and package Jetson sources |
| [test_dashboard.py](dashboard/test_dashboard.py) and [test_viewer.cjs](dashboard/test_viewer.cjs) | Run `make test` and, with Node.js available, `node test_viewer.cjs` in the dashboard directory |
