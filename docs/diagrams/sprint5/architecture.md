# System architecture and proposed code layout

Status: planned. New names below are proposed, not existing files.

```mermaid
flowchart TD
    IMU[MPU9250 and AK8963] -->|SPI3 master| S[SensorTask]
    S -->|ordered sample queue| A[AttitudeTask]
    S -->|latest sample mailbox| T[TelemetryTask]
    A -->|attitude snapshot| D[DebugTask]
    T -->|SPI1 slave and DATA_READY| K[Jetson kernel driver]
    K -->|FIFO and poll| U[Userspace reader]
    U --> P[CSV and plotting]
    A -.-> X[Versioned extended telemetry later]
```

The sensor and telemetry tasks are independent of estimator success: a valid accelerometer/gyro sample remains publishable if the magnetic field is disturbed. A single estimator queue consumer maintains ordered updates. Debug output cannot block acquisition. No Jetson IPC activity until the startup calibration and transport initialization pass. Preserve original Sprint 3 and 4 project directories.

## Proposed firmware project

```text
firmware/stm32/cubeide_projects/sprint5-realtime-integration/
  Core/Inc/ and Core/Src/
    main.* / freertos.c              # generated startup and RTOS hooks
    mpu9250.* / ak8963.*             # port known-good drivers
    sensor_calibration.*             # reuse, split into bounded startup states
    attitude_estimator.*             # Mahony reference
    imu_service.*                    # init, acquire, timestamp, calibrate
    imu_sample.*                     # internal typed sample and validity flags
    sensor_task.*                    # sole SPI3 owner
    attitude_task.*                  # ordered sample processing
    telemetry_task.*                 # latest valid six-axis sample
    ipc_transport.*                  # SPI1 state machine, buffer and ready line
    attitude_eskf.*                  # later estimator
    diagnostics.*                    # counters, snapshots and timing
  tests/                             # host tests, excluded from target build
```

Existing shared header, kernel module and userspace reader stay in their current top-level directories. Changes to these shared components must keep legacy layout and be reviewed independently. Extended output will have a separate contract and explicit mode selection, not a longer transfer fed to a legacy reader.

## Interfaces to establish before coding

| Interface | Ownership | Data |
| --- | --- | --- |
| Sensor read | SensorTask only | raw and physical values, acquisition timestamp, sequence, flags |
| Estimator input | copied queue elements | accel g or SI (adapter explicit), gyro rad/s, aligned mag µT, validity |
| Telemetry source | length-one overwrite mailbox | latest finite, valid accel/gyro sample, age |
| SPI transmission | TelemetryTask plus bounded ISR completion | immutable 36-byte packet and transfer result |
| Debug snapshot | producer copies under short synchronization | attitude, calibration state, counters |

No pointer into a mutable driver buffer may cross task boundaries. Do not hold a lock while performing SPI, printing or waiting. A versioned extension may include quaternion, magnetometer, status, sequence and CRC; specify it only after the base path is verified.

## State machine

BOOT → SELF_TEST → GYRO_CAL → REFERENCE_INIT → RUN. Faults enter DEGRADED or FAULT with diagnostics; recover through bounded reinitialization. Mag failure permits six-axis fallback; accel/gyro invalidity suppresses real-sample publication. Calibration may time out rather than hang forever. Establish startup reference with actual stationary samples; not a substitute for six-face calibration.
