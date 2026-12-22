# Sprint 5 — Real-time heterogeneous sensor integration

**Status:** Proposed design baseline; implementation and acceptance pending.  
**Baseline:** `v0.4-sprint4` (`d16bbef6773e9b9857561fcd316f3823f331ada9`).  
**Branch:** `feature/sprint5-realtime-integration`.  
**Target release:** `v0.5-sprint5`.

## Objective

Deliver measured acceleration and angular velocity from the NUCLEO-H753ZI to Jetson Nano userspace through the existing 36-byte SPI IPC interface. Retain the nine-axis sensor path and Mahony reference estimator; add a separate error-state EKF and versioned attitude output after the basic transport works.

## Design documents

- [Requirements and milestones](../sprint5/requirements.md)
- [System architecture and code plan](../sprint5/architecture.md)
- [Hardware and bring-up](../sprint5/hardware_setup.md)
- [RTOS, timing and ownership](../sprint5/rtos_timing.md)
- [IPC protocol and Linux integration](../sprint5/ipc_contract.md)
- [Estimator design](../sprint5/estimator_design.md)
- [Verification and benchmarks](../sprint5/validation_plan.md)
- [Build, CI and release](../sprint5/ci_release.md)
- [Baseline audit and decision log](../sprint5/baseline_audit.md)

- [M1 implementation and bench acceptance](../sprint5/m1_implementation.md)

## Implementation order

1. Audit tagged source, exact local CubeIDE project and Jetson environment; reproduce Sprint 3/4 independently.
2. Start the RTOS and port acquisition/calibration/Mahony with IPC disabled.
3. Restore SPI1 with known dummy packets; prove handshake and recovery.
4. Replace dummy values with measured samples and verify `/dev/telem0`.
5. Develop and compare ESKF against Mahony, improve calibration, add versioned attitude output and plotting.
6. Execute performance, fault and endurance tests; publish repeatable build and release evidence.

## Closure rule

All mandatory acceptance tests must pass or have an explicitly approved scope change. SWV is optional if equivalent plotting works. Calibration limitations must be visible; no flight-readiness claim. Historical Sprint 1–4 releases remain immutable. See [validation plan](../sprint5/validation_plan.md).
