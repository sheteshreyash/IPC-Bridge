/*
 * mpu9250_bringup.h
 *
 *  Created on: Nov 24, 2026
 *      Author: msi_katana_12
 */

#ifndef INC_MPU9250_BRINGUP_H_
#define INC_MPU9250_BRINGUP_H_

#include "mpu9250.h"
#include <stdint.h>

void MPU9250_BringupBlockingTest(
    SPI_HandleTypeDef *spi,
    UART_HandleTypeDef *uart,
    GPIO_TypeDef *cs_port,
    uint16_t cs_pin
);

#endif /* INC_MPU9250_BRINGUP_H_ */
