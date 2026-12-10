/*
 * mpu9250.h
 *
 *  Created on: Nov 24, 2026
 *      Author: msi_katana_12
 */

#ifndef INC_MPU9250_H_
#define INC_MPU9250_H_

#include "stm32h7xx_hal.h"
#include <stdint.h>

#define MPU9250_WHO_AM_I_REG       0x75U
#define MPU9250_WHO_AM_I_VALUE     0x71U

#define MPU9250_REG_SMPLRT_DIV     0x19U
#define MPU9250_REG_CONFIG         0x1AU
#define MPU9250_REG_GYRO_CONFIG    0x1BU
#define MPU9250_REG_ACCEL_CONFIG   0x1CU
#define MPU9250_REG_ACCEL_CONFIG2  0x1DU

#define MPU9250_REG_INT_PIN_CFG    0x37U
#define MPU9250_REG_INT_ENABLE     0x38U
#define MPU9250_REG_INT_STATUS     0x3AU
#define MPU9250_DATA_READY_MASK    0x01U

#define MPU9250_REG_USER_CTRL      0x6AU
#define MPU9250_REG_PWR_MGMT_1     0x6BU
#define MPU9250_REG_PWR_MGMT_2     0x6CU

#define MPU9250_REG_ACCEL_XOUT_H   0x3BU

#define MPU9250_READ_MASK          0x80U

#define MPU9250_ACCEL_SENSITIVITY  16384.0f
#define MPU9250_GYRO_SENSITIVITY   65.5f
#define MPU9250_GYRO_RANGE_DPS      500U
#define MPU9250_GYRO_CONFIG_VALUE   0x08U

#define MPU9250_GRAVITY            9.80665f
#define MPU9250_DEG_TO_RAD         0.017453292519943295f

#define MPU9250_DATA_LENGTH        14U
#define MPU9250_SPI_TIMEOUT_MS     20U

typedef struct
{
    SPI_HandleTypeDef *hspi;

    GPIO_TypeDef *cs_port;
    uint16_t cs_pin;

} MPU9250_Handle_t;


typedef struct
{
    int16_t accel_raw[3];
    int16_t temperature_raw;
    int16_t gyro_raw[3];

    float accel_g[3];
    float accel_mps2[3];

    float gyro_dps[3];
    float gyro_rad_s[3];

    float temperature_c;

} MPU9250_Sample_t;


HAL_StatusTypeDef MPU9250_ReadRegister(
    MPU9250_Handle_t *dev,
    uint8_t reg,
    uint8_t *value
);


HAL_StatusTypeDef MPU9250_WriteRegister(
    MPU9250_Handle_t *dev,
    uint8_t reg,
    uint8_t value
);


HAL_StatusTypeDef MPU9250_Init(
    MPU9250_Handle_t *dev,
    uint8_t *who_am_i
);


HAL_StatusTypeDef MPU9250_ReadSample(
    MPU9250_Handle_t *dev,
    MPU9250_Sample_t *sample
);


#endif /* INC_MPU9250_H_ */
