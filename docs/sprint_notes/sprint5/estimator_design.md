# Mahony baseline and attitude error-state EKF

This document records the estimator design. See [M4](m4_implementation.md) for the implemented attitude and gyro bias filter and [M6](m6_implementation.md) for measured agreement.

## Conventions

Use existing Sprint 4 right-handed sensor frame, local world +Z up, quaternion scalar-first `[w,x,y,z]` mapping sensor to world. Internal angular velocity rad/s, acceleration specific force in g for Mahony or m/s² with explicit conversion, aligned magnetic field µT. Euler ZYX degrees only for output. Initial yaw zero/local, not geographic north. Relative quaternion `conjugate(q_ref) ⊗ q`. Keep existing Mahony implementation frozen as comparison baseline. Replay identical timestamps, calibration and quality flags into both estimators.

## Error-state model (right multiplicative)

Nominal state: unit quaternion q and gyro bias b (3-vector). Error state: δx = [δθ, δb] (6 components), `q_true = q_nom ⊗ Exp(δθ)`, `b_true = b_nom + δb`. With startup bias already removed by sensor pipeline, ESKF bias state represents residual bias only; do not subtract startup bias twice. `ω = ω_measured - b`. Propagate q with quaternion exponential, b with random walk. Continuous error dynamics F = [[-skew(ω), -I], [0, 0]], noise input G = diag(-I, I) for gyro noise and bias random walk under this convention. Discretize with documented approximation or matrix exponential; compute Qd consistently from noise densities, not arbitrary per-sample units. P propagation: Φ P Φᵀ + Qd.

For normalized gravity or magnetic reference vector r in local world, predicted sensor vector h = R(q)ᵀ r. For right perturbation, residual z-h has H = [skew(h), 0]. Gravity reference is +Z for stationary specific force, not downward acceleration; verify sign by synthetic upside-down test. Use a local field reference only after stationary capture and axis alignment; reject disturbed measurements. Normalized vector observation lives on a tangent plane (2 DOF); project residual/Jacobian/noise onto that plane or justify an alternate model. Apply innovation gating with documented degrees of freedom and threshold; initial 99% chi-square threshold 9.21 for 2 DOF. Solve innovation system rather than explicit matrix inverse. Joseph covariance update, inject δθ via quaternion exponential and δb additively, then reset error coordinates with matching reset Jacobian (right error small-angle J ≈ I - 0.5 skew(δθ)). Symmetrize P and check finite/PSD in tests; do not silently clamp invalid estimates.

## Conditions and calibration

- Reuse startup gyro bias estimate; collect stationary noise logs and estimate tuning parameters. Document sample rate, units and temperature.
- Accelerometer norm gating alone cannot detect all translational acceleration; treat corrections as conditional. Six-face calibration requires stable fixture and axis coverage.
- Magnetometer factory adjustment is not hard/soft-iron calibration; use multi-orientation data, fit and validate on held-out samples before claiming accuracy. Suspended cable setup restricts coverage.
- Reject invalid dt and clipping, count missed updates, handle gaps/reinitialization explicitly. Gyro-only yaw drifts without a trustworthy heading reference; bias observability depends on motion and reference vectors.

## Tests before target integration

1. Quaternion algebra, coordinate signs, finite-difference checks of F/H/reset Jacobian, normalization and wrap.
2. Stationary upright/upside-down, known rotations, injected bias, variable dt and noise; compare ground truth using quaternion angular distance (sign-invariant).
3. Disturbed accel/mag, missing/stale mag, clipping and timing gaps; check rejection and recovery.
4. Covariance symmetry/PSD, innovation consistency, long run and deterministic replay. Log NIS; use NEES only where truth is known.
5. Measure target CPU cycles and stack; run both estimators on same logged input or offline if dual execution misses deadlines.

No superiority claim until quantitative comparison. SWV not required if UART or Linux plots provide equivalent evidence.
