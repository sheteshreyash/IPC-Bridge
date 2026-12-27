# IPC-Bridge Sprint 5 | M4 attitude estimation

M4 runs Mahony and an attitude-only error-state Kalman filter (ESKF) on the same ordered IMU samples. Mahony remains the primary estimate. The ESKF runs in parallel for comparison. SPI1 retains the M3 36-byte accelerometer and gyro packet.

## Firmware path

Paths below are relative to `firmware/stm32/cubeide_projects/sprint5-realtime-integration/Core/Src/`.

| Source | Responsibility |
| --- | --- |
| `sprint5_app.c` | Own SPI3 in the sensor task, estimate startup gyro bias, detect clipping and send ordered samples through an eight-entry queue. |
| `s5_attitude.c` | Validate sequence and time, acquire a common initial reference, run both filters and publish the latest paired snapshot. |
| `attitude_estimator.c` | Provide the Mahony baseline, quaternion initialization and absolute and relative Euler conversion. |
| `s5_eskf.c` | Propagate the nominal quaternion and residual gyro bias, update the six-state error covariance and apply accepted observations. |

## Initialization and recovery

The sensor task waits for 500 accepted samples for startup bias estimation. The firmware attempts AK8963 initialization before gyro calibration. If the probe fails, it stops auxiliary polling, reinitializes the MPU and retries without the magnetometer. The failure remains visible in S5_DIAG. A successful MPU identity read alone does not establish magnetometer availability.

Fusion acquires a 50-sample quiet window for its initial reference. The board can remain tilted and inverted. Motion can delay initialization. Relative orientation uses the inverse initial quaternion multiplied by the current quaternion. A rotation around gravity can affect multiple relative Euler components on this mount.

A clipped input, sequence break or interval outside 2–30 ms invalidates the reference. After reacquisition the epoch increments. Compare records within a single epoch only. A numerical ESKF failure invalidates that estimate while Mahony can continue. Check both validity flags and error counters.

## Estimator design

Gyro rates enter fusion in degrees per second and convert to radians per second. The ESKF integrates the rate after subtracting residual bias. Its error state contains three small rotation errors and three bias errors. It uses first-order covariance propagation, two-dimensional tangent-plane direction residuals, a normalized innovation squared gate of 9.21, Joseph covariance updates and a quaternion error reset.

Accelerometer updates require a norm from 0.90 to 1.10 g and direction consistency. Without a field reference, the filter projects the gravity gain away from the gravity axis for both rotation and bias. It keeps a small numerical floor for the unobservable heading direction. This covariance cannot quantify absolute heading uncertainty. Residual yaw drift remains possible.

A valid stable local magnetic reference enables magnetic corrections. The field magnitude and direction gates cannot establish magnetic calibration. No absolute north or navigation accuracy claim is made.

## Verification

Run from the repository root with the original M3 Jetson capture available.

```bash
sh tools/sprint5/fusion.sh
sh tools/sprint5/verify.sh
sh tools/sprint5/fusion.sh benchmarks/sprint5/M3/m3-rate-02.csv > /tmp/m3-paired.csv
```

The last command replays rounded six-axis measurements. It cannot reproduce magnetic updates or all firmware quality flags. Record the actual output before marking replay complete.

The 60-second synthetic roll test with a 0.3°/s injected X bias reported 0.14907° Mahony RMSE and 0.01746° ESKF RMSE in both upright and inverted cases. M5 bench run 03 measured under 1° maximum disagreement per axis across 696 valid epoch 2 pairs. Magnetic updates were unavailable in that run. See [M6](m6_implementation.md) for the later Release capture with magnetic corrections.

## Remaining acceptance work

Record measured replay, long-duration drift and independent known-angle accuracy where feasible. Document the suspended mount limitation if fixture calibration is deferred. M6 confirmed AK8963 acquisition. Magnetic calibration remains open. Agreement between estimators sharing the same sensors cannot establish true angle error.
