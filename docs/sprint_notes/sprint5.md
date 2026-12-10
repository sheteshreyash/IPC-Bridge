# Sprint 5 — Real-time heterogeneous sensor integration (planned)

## Objective

Combine the Sprint 3 dummy IPC infrastructure and Sprint 4 standalone sensor pipeline without silently changing the existing 36-byte ABI.

1. Audit the final Sprint 4 tag and Sprint 3 IPC code.
2. Move acquisition/calibration and attitude estimation into scheduled FreeRTOS tasks; replace the blocking application.
3. Implement thread-safe sample exchange with explicit timestamps, validity and drop counters.
4. Restore SPI1 slave + DATA_READY transport and map actual accel/gyro samples into the established ABI with agreed units, saturation and timestamp semantics.
5. Validate kernel driver, kfifo and `/dev/telem0` real samples on Jetson Nano.
6. Implement an error-state EKF and compare against the Mahony baseline.
7. Improve calibration, dynamic accuracy, timing, latency, CPU utilization and endurance; document limitations.
8. Resolve SWV or use alternative live plotting; version any attitude/extended telemetry separately.
9. Release after end-to-end acceptance (`v0.5-sprint5` proposed).

No milestone here is claimed complete.
