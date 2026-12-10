/*
 * mpu9250.c
 *
 *  Created on: Nov 24, 2026
 *      Author: msi_katana_12
 */

#include "mpu9250.h"
#include <stddef.h>


/* All public operations require a valid SPI handle and one CS GPIO pin. */
static uint8_t MPU9250_IsValidHandle(const MPU9250_Handle_t *dev)
{
    return (dev != NULL) && (dev->hspi != NULL) &&
           (dev->cs_port != NULL) && (dev->cs_pin != 0U) &&
           ((dev->cs_pin & (dev->cs_pin - 1U)) == 0U);
}

static void MPU9250_Select(MPU9250_Handle_t *dev)
{
    HAL_GPIO_WritePin(
        dev->cs_port,
        dev->cs_pin,
        GPIO_PIN_RESET
    );
}


static void MPU9250_Deselect(MPU9250_Handle_t *dev)
{
    HAL_GPIO_WritePin(
        dev->cs_port,
        dev->cs_pin,
        GPIO_PIN_SET
    );
}


static int16_t MPU9250_ReadInt16BE(const uint8_t *data)
{
    uint16_t value =
        ((uint16_t)data[0] << 8U) |
        (uint16_t)data[1];

    return (int16_t)value;
}


HAL_StatusTypeDef MPU9250_ReadRegister(
    MPU9250_Handle_t *dev,
    uint8_t reg,
    uint8_t *value)
{
    if (!MPU9250_IsValidHandle(dev) || (value == NULL))
        return HAL_ERROR;

    uint8_t tx[2] = {0};
    uint8_t rx[2] = {0};

    tx[0] = reg | MPU9250_READ_MASK;

    MPU9250_Select(dev);

    HAL_StatusTypeDef status =
        HAL_SPI_TransmitReceive(
            dev->hspi,
            tx,
            rx,
            2,
            MPU9250_SPI_TIMEOUT_MS
        );

    MPU9250_Deselect(dev);

    if (status == HAL_OK)
        *value = rx[1];

    return status;
}


HAL_StatusTypeDef MPU9250_WriteRegister(
    MPU9250_Handle_t *dev,
    uint8_t reg,
    uint8_t value)
{
    if (!MPU9250_IsValidHandle(dev))
        return HAL_ERROR;

    uint8_t tx[2];

    tx[0] = reg & 0x7FU;
    tx[1] = value;

    MPU9250_Select(dev);

    HAL_StatusTypeDef status =
        HAL_SPI_Transmit(
            dev->hspi,
            tx,
            2,
            MPU9250_SPI_TIMEOUT_MS
        );

    MPU9250_Deselect(dev);

    return status;
}


HAL_StatusTypeDef MPU9250_Init(
    MPU9250_Handle_t *dev,
    uint8_t *who_am_i)
{
    if (who_am_i == NULL)
        return HAL_ERROR;

    *who_am_i = 0U;
    if (!MPU9250_IsValidHandle(dev))
        return HAL_ERROR;

    // Ensure inactive CS before communication.
    MPU9250_Deselect(dev);

    HAL_Delay(100);

    // Verify sensor identity.
    HAL_StatusTypeDef status =
        MPU9250_ReadRegister(
            dev,
            MPU9250_WHO_AM_I_REG,
            who_am_i
        );

    if (status != HAL_OK)
        return status;

    if (*who_am_i != MPU9250_WHO_AM_I_VALUE)
        return HAL_ERROR;

    // Software reset.
    status = MPU9250_WriteRegister(
        dev,
        MPU9250_REG_PWR_MGMT_1,
        0x80U
    );

    if (status != HAL_OK)
        return status;

    HAL_Delay(100);

    // Disable the external I2C interface.
    // The internal I2C master can be enabled later
    // for AK8963 magnetometer acquisition.
    status = MPU9250_WriteRegister(
        dev,
        MPU9250_REG_USER_CTRL,
        0x10U
    );

    if (status != HAL_OK)
        return status;

    // Wake up and select PLL clock.
    status = MPU9250_WriteRegister(
        dev,
        MPU9250_REG_PWR_MGMT_1,
        0x01U
    );

    if (status != HAL_OK)
        return status;

    HAL_Delay(10);

    /* Register settings and masks for readback. Reserved bits are ignored. */
    static const struct
    {
        uint8_t reg;
        uint8_t value;
        uint8_t mask;
    } config[] =
    {
        {MPU9250_REG_PWR_MGMT_2,    0x00U, 0x3FU}, /* All six axes enabled */
        {MPU9250_REG_CONFIG,        0x03U, 0x3FU}, /* Gyro DLPF */
        {MPU9250_REG_SMPLRT_DIV,     9U,   0xFFU}, /* 100 Hz nominal */
        {MPU9250_REG_GYRO_CONFIG, MPU9250_GYRO_CONFIG_VALUE, 0xFBU}, /* +/-500 dps, DLPF on */
        {MPU9250_REG_ACCEL_CONFIG,  0x00U, 0xF8U}, /* +/-2g */
        {MPU9250_REG_ACCEL_CONFIG2, 0x03U, 0x0FU}, /* Accel DLPF */
        {MPU9250_REG_INT_PIN_CFG,   0x20U, 0xFEU}, /* Latched; clear on INT_STATUS read */
        {MPU9250_REG_INT_ENABLE,    MPU9250_DATA_READY_MASK, 0x01U}
    };

    for (size_t i = 0U; i < sizeof(config) / sizeof(config[0]); i++)
    {
        status = MPU9250_WriteRegister(dev, config[i].reg, config[i].value);
        if (status != HAL_OK)
            return status;
    }

    /* Allow the accelerometer and gyro to settle before reading samples. */
    HAL_Delay(100U);

    uint8_t readback = 0U;

    status = MPU9250_ReadRegister(dev, MPU9250_REG_USER_CTRL, &readback);
    if (status != HAL_OK)
        return status;
    if ((readback & 0x70U) != 0x10U)
        return HAL_ERROR;

    status = MPU9250_ReadRegister(dev, MPU9250_REG_PWR_MGMT_1, &readback);
    if (status != HAL_OK)
        return status;
    if ((readback & 0x7FU) != 0x01U)
        return HAL_ERROR;

    for (size_t i = 0U; i < sizeof(config) / sizeof(config[0]); i++)
    {
        status = MPU9250_ReadRegister(dev, config[i].reg, &readback);
        if (status != HAL_OK)
            return status;
        if ((readback & config[i].mask) != (config[i].value & config[i].mask))
            return HAL_ERROR;
    }

    /* Check identity again after reset and configuration. */
    status = MPU9250_ReadRegister(dev, MPU9250_WHO_AM_I_REG, &readback);
    if (status != HAL_OK)
        return status;
    if (readback != MPU9250_WHO_AM_I_VALUE)
        return HAL_ERROR;

    return HAL_OK;
}


HAL_StatusTypeDef MPU9250_ReadSample(
    MPU9250_Handle_t *dev,
    MPU9250_Sample_t *sample)
{
    if (!MPU9250_IsValidHandle(dev) || (sample == NULL))
        return HAL_ERROR;

    uint8_t tx[1U + MPU9250_DATA_LENGTH] = {0};
    uint8_t rx[1U + MPU9250_DATA_LENGTH] = {0};

    // Read register 0x3B onwards.
    tx[0] = MPU9250_REG_ACCEL_XOUT_H |
            MPU9250_READ_MASK;

    MPU9250_Select(dev);

    HAL_StatusTypeDef status =
        HAL_SPI_TransmitReceive(
            dev->hspi,
            tx,
            rx,
            sizeof(tx),
            MPU9250_SPI_TIMEOUT_MS
        );

    MPU9250_Deselect(dev);

    if (status != HAL_OK)
        return status;

    const uint8_t *data = &rx[1];

    sample->accel_raw[0] =
        MPU9250_ReadInt16BE(&data[0]);

    sample->accel_raw[1] =
        MPU9250_ReadInt16BE(&data[2]);

    sample->accel_raw[2] =
        MPU9250_ReadInt16BE(&data[4]);

    sample->temperature_raw =
        MPU9250_ReadInt16BE(&data[6]);

    sample->gyro_raw[0] =
        MPU9250_ReadInt16BE(&data[8]);

    sample->gyro_raw[1] =
        MPU9250_ReadInt16BE(&data[10]);

    sample->gyro_raw[2] =
        MPU9250_ReadInt16BE(&data[12]);


    for (uint8_t i = 0U; i < 3U; i++)
    {
        sample->accel_g[i] =
            sample->accel_raw[i] /
            MPU9250_ACCEL_SENSITIVITY;

        sample->accel_mps2[i] =
            sample->accel_g[i] *
            MPU9250_GRAVITY;

        sample->gyro_dps[i] =
            sample->gyro_raw[i] /
            MPU9250_GYRO_SENSITIVITY;

        sample->gyro_rad_s[i] =
            sample->gyro_dps[i] *
            MPU9250_DEG_TO_RAD;
    }

    sample->temperature_c =
        ((float)sample->temperature_raw / 333.87f)
        + 21.0f;

    return HAL_OK;
}
