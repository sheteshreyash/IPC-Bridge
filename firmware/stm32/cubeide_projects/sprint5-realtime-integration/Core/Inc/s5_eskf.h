#ifndef S5_ESKF_H
#define S5_ESKF_H
#include "attitude_estimator.h"
typedef float Matrix6[6][6];
typedef struct {
    AttitudeEstimator pose;
    float bias[3], field[3], nis[2];
    Matrix6 p, transform, scratch; /* task-owned workspace */
    uint32_t rejected[2];
} S5Eskf;
void Eskf_Init(S5Eskf *e, const AttitudeEstimator *initial);
int Eskf_Step(S5Eskf *e, const float *a, const float *gyro,
              const float *mag, float dt, int capture_field);
#endif
