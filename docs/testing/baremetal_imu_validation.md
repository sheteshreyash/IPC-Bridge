# Sprint 4 bench validation

## Observed evidence (prior bench captures, not a fresh test of the assembled archive)

| Check | Observation |
| --- | --- |
| Raw IMU | Stationary and moving axes responded; one capture reached 28,870 samples with ERR:0 |
| Gyro bias | GYRO CAL OK, example biases -664, +76, +295 mdps (earlier range/run) |
| Accelerometer | Stationary magnitude near 1 g; full six-face calibration disabled |
| Magnetometer | M increasing to 1905, E:0, O:0, AGE:0 in captured sample; NR:15, D:9 indicate not-ready/overrun events |
| Attitude | RPY_MD:-106,1,-285 V:1 A:1 M:1 REF:1 CL:0 GAP:0 ME:0 in one stationary capture |
| Debug | SystemCoreClock 64000000; roll +0.0428°, pitch -0.0514°, yaw -0.0927° in Live Expressions |
| SWV | Empty timeline despite valid Live Expressions; not passed |

Startup identity and readback success are inferred from runtime flow where startup logs were not captured. Magnetic magnitude was elevated (~64–82 µT); absolute compass accuracy is not established. Zero errors in a capture do not prove no dropped sensor updates. No formal dynamic angle accuracy or end-to-end real sensor IPC validation has been performed.

## Release acceptance (repeat on assembled project)

- Clean CubeIDE build and flash; verify `WHO_AM_I=0x71`, AK8963 WIA=0x48 and register setup from startup logs.
- Verify gyro range ±500 dps, gyro calibration success, accel skipped explicitly and valid relative RPY output.
- Confirm selected SPI prescaler on target; keep sensor still during startup, then gently rotate the sensor itself. Check flags and error counters; capture stationary data and timing.
- Verify Live Expressions roll_deg, pitch_deg, yaw_deg, attitude_valid. SWV remains deferred.
- Record the exact source revision and observed results before creating release tag. Do not claim flight readiness or full calibration.
