/*
 * ak8963.h
 *
 *  Created on: Dec 10, 2026
 *      Author: msi_katana_12
 */

#ifndef INC_AK8963_H_
#define INC_AK8963_H_

#include "mpu9250.h"

typedef struct {
    MPU9250_Handle_t *imu;
    uint8_t wia, asa[3], last_mst_status;
    uint8_t ready;
    const char *init_stage;
    float adjustment[3];
} AK8963_Handle_t;

typedef struct {
    int16_t raw[3];          /* native AK8963 axes */
    float native_ut[3];      /* factory sensitivity adjustment applied */
    float imu_ut[3];         /* aligned to accel/gyro axes, NOT field calibrated */
    uint8_t st1, st2;
} AK8963_Sample_t;

typedef enum {
    AK8963_OK = 0, AK8963_NOT_READY, AK8963_OVERFLOW,
    AK8963_BUS_ERROR, AK8963_BAD_MODE
} AK8963_Result;

/* Call after MPU9250_Init. Single owner of SPI3 and auxiliary bus. */
HAL_StatusTypeDef AK8963_Init(AK8963_Handle_t *mag, MPU9250_Handle_t *imu);
HAL_StatusTypeDef AK8963_Stop(AK8963_Handle_t *mag);
/* Call once per fresh MPU data-ready event, after reading accel/gyro.
 * Sample is updated only on AK8963_OK; ST1.DOR may flag a missed conversion. */
AK8963_Result AK8963_Read(AK8963_Handle_t *mag, AK8963_Sample_t *sample);

#endif /* INC_AK8963_H_ */
