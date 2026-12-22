/*
 * attitude_estimator.h
 *
 *  Created on: Dec 10, 2026
 *      Author: msi_katana_12
 */

#ifndef INC_ATTITUDE_ESTIMATOR_H_
#define INC_ATTITUDE_ESTIMATOR_H_

#include <stdint.h>
/* Right-handed sensor frame; q rotates sensor vectors into local world.
 * Local world +Z is up, initial Euler yaw is zero (not compass north).
 * Inputs: specific force in g, angular velocity rad/s, aligned magnetic uT.
 * Euler output ZYX in degrees, roll/yaw [-180,180], pitch [-90,90]. */
typedef struct { float w,x,y,z; } AttitudeQuat;
typedef struct {
    AttitudeQuat q, reference;
    float mag_world[3], mag_norm;
    uint8_t initialized, mag_reference, accel_used, mag_used;
} AttitudeEstimator;
void Attitude_Reset(AttitudeEstimator *s);
int Attitude_Init(AttitudeEstimator *s, const float accel_g[3]);
/* Capture local field direction once; caller must establish stationarity.
 * Does not change q or reference. Returns 0 for unusable field. */
int Attitude_SetMagReference(AttitudeEstimator *s, const float mag_ut[3]);
/* mag_ut=NULL for stale/invalid data. Rejects dt outside 2..30 ms.
 * Caller must detect gyro clipping and skip the update in that case. */
int Attitude_Update(AttitudeEstimator *s, const float accel_g[3],
                    const float gyro_rad_s[3], const float *mag_ut, float dt);
void Attitude_GetEuler(const AttitudeEstimator *s, float absolute[3], float relative[3]);

#endif /* INC_ATTITUDE_ESTIMATOR_H_ */
