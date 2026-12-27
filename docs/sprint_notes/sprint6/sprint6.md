# Sprint 6 · Final system evaluation

[Project home](../../../README.md) · [Design](design.md) · [Results](results.md) · [Test matrix](validation.md) · [Reproduction](reproduce.md) · [Release notes](release_notes.md)

## Engineering question

Can a microcontroller keep estimating attitude while a Linux application receives real IMU data at roughly 100 Hz? How does the system behave when the application stops reading?

The Jetson sustained 99.965 Hz in two independent runs longer than an hour. In a separate pressure test, a three-second pause filled the driver queue. The reader detected a gap and then received 1,000 consecutive intervals. An application that needs every sample must handle these gaps explicitly.

## What changed in Sprint 6

This review uses the tagged Sprint 5 implementation at `48e5473f890746721541dbc562c45d27126d32f0`. It updates documentation and figures only. The firmware, wire format, kernel driver, userspace tools and CI workflows are unchanged. No additional hardware run was performed.

| Milestone | Deliverable | What a reviewer can verify |
| --- | --- | --- |
| M1 · Audit | [Repository review](audit.md) | Baseline, evidence inventory and corrections |
| M2 · Analysis | [Bench results](results.md) | Timing, CPU, memory, estimator agreement and packet loss |
| M3 · Figures | [Benchmark comparison](benchmarks.png) | Build and run comparisons with units |
| M4 · Architecture | [Design rationale](design.md) | How freshness, ordering and host backpressure interact |
| M5 · Reproduction | [Offline checks](reproduce.md) | Which checks run on a laptop and which require archived data |
| M6 · Closeout | [T01–T16 assessment](validation.md) and [release notes](release_notes.md) | Scope and remaining uncertainties |

## Conclusion

The implementation supports a bench demonstration of acquisition, relative attitude estimation and Linux telemetry. The strongest evidence concerns continuity at the reader and processor headroom. The capture summaries cannot establish every source sample's fate, absolute angle accuracy or worst-case latency.

The documentation scope can close here. Retain the original [acceptance targets](../sprint5/validation_plan.md) alongside the assessment so readers can distinguish completed observations from open engineering work. Any future deployment that relies on guaranteed delivery, independent power cycling or calibrated heading needs additional evidence.
