#ifndef S5_ATTITUDE_H
#define S5_ATTITUDE_H
#include <stdint.h>
#include "attitude_estimator.h"
#include "sensor_calibration.h"
typedef struct {
    uint32_t seq, ms;
    float accel[3], gyro[3], mag[3]; /* g, deg/s, uT; sensor frame */
    uint8_t mag_valid, clipped;
} S5Sample;
typedef struct {
    uint32_t seq, ms, epoch, gaps, clips, math_errors;
    float rpy[3];
    uint8_t valid, accel_used, mag_used, mag_reference;
} S5Attitude;
typedef struct {
    AttitudeEstimator filter;
    CalibrationWindow initial;
    S5Attitude out;
    uint32_t prev_seq, prev_ms, stable_mag;
    uint8_t have_prev;
} S5Fusion;
void S5Fusion_Init(S5Fusion *f);
void S5Fusion_Invalidate(S5Fusion *f);
void S5Fusion_Push(S5Fusion *f, const S5Sample *s);
#endif
