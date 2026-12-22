/*
 * sensor_calibration.h
 *
 *  Created on: Dec 9, 2026
 *      Author: msi_katana_12
 */

#ifndef INC_SENSOR_CALIBRATION_H_
#define INC_SENSOR_CALIBRATION_H_

#include <stdint.h>

/* Sensor-frame values: acceleration in g, angular velocity in degrees/s. */
typedef struct {
    float gyro_bias_dps[3];
    float accel_bias_g[3];
    float accel_scale[3];
    uint8_t gyro_valid, accel_valid;
} SensorCalibration;

typedef struct {
    uint32_t n;
    float a_mean[3], g_mean[3];
    float a_min[3], a_max[3], g_min[3], g_max[3];
} CalibrationWindow;

void SensorCal_Reset(SensorCalibration *c);
void SensorCal_WindowReset(CalibrationWindow *w);
/* axis=-1: any stationary orientation; otherwise axis=0..2, sign=+1/-1.
 * Returns 1 on accepted sample, 0 on motion/invalid pose (window reset).
 */
int SensorCal_Push(CalibrationWindow *w, const float a[3], const float g[3],
                   int axis, int sign);
int SensorCal_SetGyro(SensorCalibration *c, const CalibrationWindow *w);
int SensorCal_SetAccel(SensorCalibration *c, const float plus[3], const float minus[3]);
void SensorCal_Apply(const SensorCalibration *c, const float a[3], const float g[3],
                     float ac[3], float gc[3]);

#endif /* INC_SENSOR_CALIBRATION_H_ */
