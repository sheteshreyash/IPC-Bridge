/*
 * sensor_calibration.c
 *
 *  Created on: Dec 9, 2026
 *      Author: msi_katana_12
 */


#include "sensor_calibration.h"

static float absf(float x) { return x < 0.0f ? -x : x; }

void SensorCal_Reset(SensorCalibration *c)
{
    *c = (SensorCalibration){0};
    for (int i = 0; i < 3; ++i) c->accel_scale[i] = 1.0f;
}

void SensorCal_WindowReset(CalibrationWindow *w)
{
    *w = (CalibrationWindow){0};
}

int SensorCal_Push(CalibrationWindow *w, const float a[3], const float g[3],
                   int axis, int sign)
{
    /* Conservative bench thresholds; not a factory calibration spec. */
    float norm2 = a[0]*a[0] + a[1]*a[1] + a[2]*a[2];
    if (!(norm2 >= 0.85f*0.85f && norm2 <= 1.15f*1.15f) ||
        axis < -1 || axis > 2 || (axis >= 0 && sign != 1 && sign != -1)) goto reject;
    for (int i = 0; i < 3; ++i) {
        if (!(absf(g[i]) <= 3.0f)) goto reject;
        if (axis >= 0) {
            if (i == axis) {
                if (!(a[i]*sign >= 0.85f && a[i]*sign <= 1.15f)) goto reject;
            } else if (!(absf(a[i]) <= 0.12f)) goto reject;
        }
    }
    ++w->n;
    for (int i = 0; i < 3; ++i) {
        if (w->n == 1U) {
            w->a_min[i] = w->a_max[i] = a[i];
            w->g_min[i] = w->g_max[i] = g[i];
        } else {
            if (a[i] < w->a_min[i]) w->a_min[i] = a[i];
            if (a[i] > w->a_max[i]) w->a_max[i] = a[i];
            if (g[i] < w->g_min[i]) w->g_min[i] = g[i];
            if (g[i] > w->g_max[i]) w->g_max[i] = g[i];
        }
        if (w->a_max[i]-w->a_min[i] > 0.06f ||
            w->g_max[i]-w->g_min[i] > 2.0f) goto reject;
        w->a_mean[i] += (a[i]-w->a_mean[i])/(float)w->n;
        w->g_mean[i] += (g[i]-w->g_mean[i])/(float)w->n;
    }
    return 1;
reject:
    SensorCal_WindowReset(w);
    return 0;
}

int SensorCal_SetGyro(SensorCalibration *c, const CalibrationWindow *w)
{
    if (w->n < 500U) return 0;
    for (int i = 0; i < 3; ++i) c->gyro_bias_dps[i] = w->g_mean[i];
    c->gyro_valid = 1U;
    return 1;
}

int SensorCal_SetAccel(SensorCalibration *c, const float plus[3], const float minus[3])
{
    /* Reject the entire solution before altering the previous calibration. */
    for (int i = 0; i < 3; ++i) {
        float span = plus[i] - minus[i];
        if (!(span >= 1.7f && span <= 2.3f && plus[i] >= 0.85f &&
              plus[i] <= 1.15f && minus[i] >= -1.15f && minus[i] <= -0.85f)) return 0;
    }
    for (int i = 0; i < 3; ++i) {
        c->accel_bias_g[i] = (plus[i] + minus[i])*0.5f;
        c->accel_scale[i] = 2.0f/(plus[i]-minus[i]);
    }
    c->accel_valid = 1U;
    return 1;
}

void SensorCal_Apply(const SensorCalibration *c, const float a[3], const float g[3],
                     float ac[3], float gc[3])
{
    for (int i = 0; i < 3; ++i) {
        ac[i] = (a[i]-c->accel_bias_g[i])*c->accel_scale[i];
        gc[i] = g[i]-c->gyro_bias_dps[i];
    }
}
