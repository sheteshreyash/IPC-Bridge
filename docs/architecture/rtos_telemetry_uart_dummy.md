# RTOS telemetry source — Sprint 3 baseline / Sprint 5 plan

Sprint 3 produces deterministic dummy measurements under FreeRTOS, builds the existing packet and signals DATA_READY for Jetson SPI transactions. Its implementation is preserved.

Sprint 4 processes real IMU samples in a standalone blocking application; it does not replace the RTOS producer or start the scheduler.

Sprint 5 will introduce task-driven real sensor acquisition, coherent sample exchange and telemetry publication. Preserve the 36-byte ABI initially, and version any extension.
