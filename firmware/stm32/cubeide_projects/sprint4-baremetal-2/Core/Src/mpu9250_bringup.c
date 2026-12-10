/*
 * mpu9250_bringup.c
 *
 *  Created on: Nov 24, 2026
 *      Author: msi_katana_12
 */

#include "mpu9250_bringup.h"
#include <stdio.h>
#include <stddef.h>
#include "sensor_calibration.h"
#include "ak8963.h"
#include "attitude_estimator.h"
#include <math.h>

#define DATA_READY_TIMEOUT_MS 100U
#define LOG_INTERVAL_SAMPLES  20U
/* 1: guided six-face calibration; 0: gyro only (accel remains uncalibrated). */
#define ENABLE_ACCEL_CALIBRATION 0
#define CAL_WINDOW_TIMEOUT_MS 60000U
#define UART_TIMEOUT_MS      100U

/* SWV: three signed 32-bit millidegree variables, written at ~25 Hz.
 * Float degrees are available in Live Expressions. Values held on invalid update. */
volatile float roll_deg, pitch_deg, yaw_deg;
volatile float absolute_roll_deg, absolute_pitch_deg, local_yaw_deg;
volatile int32_t trace_roll_mdeg, trace_pitch_mdeg, trace_yaw_mdeg;
volatile uint32_t attitude_valid, attitude_accel_used, attitude_mag_used;
volatile uint32_t attitude_mag_reference, attitude_clips, attitude_gaps;
volatile uint32_t attitude_updates, attitude_math_errors;
volatile float debug_mag_x_ut, debug_mag_y_ut, debug_mag_z_ut;
volatile uint32_t debug_mag_valid, debug_mag_count, debug_mag_age_ms;
volatile uint32_t debug_mag_not_ready, debug_mag_overflow, debug_mag_errors, debug_mag_overrun;

static HAL_StatusTypeDef UART_Print(UART_HandleTypeDef *uart,
                                    const char *message)
{
    if ((uart == NULL) || (message == NULL))
        return HAL_ERROR;

    uint16_t len = 0U;
    while ((len < 191U) && (message[len] != '\0'))
        len++;

    if (len == 0U)
        return HAL_OK;

    return HAL_UART_Transmit(uart, (uint8_t *)message, len, UART_TIMEOUT_MS);
}

/* Poll the latched data-ready status rather than delaying 10 ms after a read.
 * INT_STATUS is read-to-clear; do not read it from another context.
 */
static HAL_StatusTypeDef WaitForDataReady(MPU9250_Handle_t *imu)
{
    uint32_t start = HAL_GetTick();

    do
    {
        uint8_t flags = 0U;
        HAL_StatusTypeDef status = MPU9250_ReadRegister(
            imu, MPU9250_REG_INT_STATUS, &flags);

        if (status != HAL_OK)
            return status;

        if ((flags & MPU9250_DATA_READY_MASK) != 0U)
            return HAL_OK;

        HAL_Delay(1U);
    }
    while ((uint32_t)(HAL_GetTick() - start) < DATA_READY_TIMEOUT_MS);

    return HAL_TIMEOUT;
}

static long milli(float x)
{
    return (long)(x*1000.0f + (x >= 0.0f ? 0.5f : -0.5f));
}

/* Collect a stable window from fresh data-ready events. A motion event,
 * bus error or excessive sample gap clears the window. */
static int CollectWindow(MPU9250_Handle_t *imu, UART_HandleTypeDef *uart,
                         CalibrationWindow *w, uint32_t target, int axis, int sign)
{
    uint32_t start = HAL_GetTick(), last_report = start, prev = start;
    MPU9250_Sample_t sample;
    char msg[120];
    SensorCal_WindowReset(w);
    while ((uint32_t)(HAL_GetTick()-start) < CAL_WINDOW_TIMEOUT_MS) {
        HAL_StatusTypeDef st = WaitForDataReady(imu);
        uint32_t now = HAL_GetTick();
        if (st == HAL_OK) st = MPU9250_ReadSample(imu, &sample);
        if (st != HAL_OK || (uint32_t)(now-prev) > 20U) {
            SensorCal_WindowReset(w);
        }
        if (st == HAL_OK) {
            (void)SensorCal_Push(w, sample.accel_g, sample.gyro_dps, axis, sign);
            if (w->n >= target) return 1;
        }
        prev = now;
        if ((uint32_t)(now-last_report) >= 2000U) {
            if (st == HAL_OK)
                snprintf(msg, sizeof(msg), "CAL stable=%lu/%lu raw_mg:%ld,%ld,%ld\r\n",
                         (unsigned long)w->n, (unsigned long)target,
                         milli(sample.accel_g[0]), milli(sample.accel_g[1]), milli(sample.accel_g[2]));
            else
                snprintf(msg, sizeof(msg), "CAL acquisition error HAL=%u; retrying\r\n", (unsigned)st);
            (void)UART_Print(uart, msg);
            last_report = now;
        }
    }
    return 0;
}

static void RunCalibration(MPU9250_Handle_t *imu, UART_HandleTypeDef *uart,
                           SensorCalibration *cal)
{
    CalibrationWindow w;
    char msg[192];
    SensorCal_Reset(cal);
    (void)UART_Print(uart, "CAL: warm up sensor, keep assembly still.\r\n");
    HAL_Delay(3000U);
    do {
        (void)UART_Print(uart, "GYRO: hold still in any orientation (500 samples).\r\n");
        if (CollectWindow(imu, uart, &w, 500U, -1, 1) && SensorCal_SetGyro(cal, &w)) break;
        (void)UART_Print(uart, "GYRO: timeout; retrying. Check motion/wiring.\r\n");
    } while (1);
    snprintf(msg, sizeof(msg), "GYRO CAL OK bias_mdps:%ld,%ld,%ld\r\n",
             milli(cal->gyro_bias_dps[0]), milli(cal->gyro_bias_dps[1]), milli(cal->gyro_bias_dps[2]));
    (void)UART_Print(uart, msg);
#if ENABLE_ACCEL_CALIBRATION
    float plus[3], minus[3];
    do {
        for (int axis = 0; axis < 3; ++axis) {
            for (int sign = 1; sign >= -1; sign -= 2) {
                do {
                    snprintf(msg, sizeof(msg), "ACCEL: %c%c axis UP; hold still (200 samples).\r\n",
                             sign > 0 ? '+' : '-', "XYZ"[axis]);
                    (void)UART_Print(uart, msg);
                    if (CollectWindow(imu, uart, &w, 200U, axis, sign)) break;
                    (void)UART_Print(uart, "ACCEL: timeout; retry same face.\r\n");
                } while (1);
                if (sign > 0) plus[axis] = w.a_mean[axis];
                else minus[axis] = w.a_mean[axis];
                snprintf(msg, sizeof(msg), "FACE %c%c OK mean_mg:%ld,%ld,%ld\r\n",
                         sign > 0 ? '+' : '-', "XYZ"[axis],
                         milli(w.a_mean[0]), milli(w.a_mean[1]), milli(w.a_mean[2]));
                (void)UART_Print(uart, msg);
            }
        }
        if (SensorCal_SetAccel(cal, plus, minus)) break;
        (void)UART_Print(uart, "ACCEL: invalid solution; repeat six faces.\r\n");
    } while (1);
    snprintf(msg, sizeof(msg), "ACCEL CAL OK bias_mg:%ld,%ld,%ld scale_x1000:%ld,%ld,%ld\r\n",
             milli(cal->accel_bias_g[0]), milli(cal->accel_bias_g[1]), milli(cal->accel_bias_g[2]),
             milli(cal->accel_scale[0]), milli(cal->accel_scale[1]), milli(cal->accel_scale[2]));
    (void)UART_Print(uart, msg);
#else
    (void)UART_Print(uart, "ACCEL CAL SKIPPED; accel values are not calibrated.\r\n");
#endif
    (void)UART_Print(uart, "CAL DONE (RAM only). ACC_MG and GYRO_MDPS follow.\r\n");
}

void MPU9250_BringupBlockingTest(
    SPI_HandleTypeDef *spi,
    UART_HandleTypeDef *uart,
    GPIO_TypeDef *cs_port,
    uint16_t cs_pin)
{
    MPU9250_Handle_t imu =
    {
        .hspi = spi,
        .cs_port = cs_port,
        .cs_pin = cs_pin
    };

    MPU9250_Sample_t sample;
    char msg[192];
    uint8_t who_am_i = 0U;
    uint32_t sample_count = 0U;
    uint32_t error_count = 0U;
    uint32_t last_sample_ms = 0U;
    uint32_t last_error_ms = 0U;
    uint8_t have_previous_sample = 0U;
    uint8_t have_logged_error = 0U;

    (void)UART_Print(uart, "\r\n=== SPRINT 4 MPU9250 TEST ===\r\n");

    HAL_StatusTypeDef status = MPU9250_Init(&imu, &who_am_i);

    snprintf(msg, sizeof(msg), "WHO_AM_I = 0x%02X\r\n", (unsigned)who_am_i);
    (void)UART_Print(uart, msg);

    if (status != HAL_OK)
    {
        snprintf(msg, sizeof(msg),
                 "MPU9250 INITIALIZATION FAILED (HAL status=%u)\r\n",
                 (unsigned)status);
        (void)UART_Print(uart, msg);

        if (who_am_i == 0x73U)
            (void)UART_Print(uart, "ID suggests MPU-9255; verify variant.\r\n");
        else if (who_am_i == 0x70U)
            (void)UART_Print(uart, "ID suggests MPU-6500; no internal magnetometer.\r\n");
        else if ((who_am_i == 0x00U) || (who_am_i == 0xFFU))
            (void)UART_Print(uart, "Check power, CS, SCK, MOSI and MISO.\r\n");
        else if (who_am_i == MPU9250_WHO_AM_I_VALUE)
            (void)UART_Print(uart, "ID matched; check reset/configuration readback.\r\n");
        else
            (void)UART_Print(uart, "Unexpected sensor ID.\r\n");

        /* Preserve the original fail-stop behavior. Reset after fixing wiring. */
        for (;;)
            HAL_Delay(500U);
    }

    (void)UART_Print(uart, "MPU9250 INITIALIZATION SUCCESSFUL\r\n");
    (void)UART_Print(uart, "100 Hz nominal ODR; +/-2g; +/-500 dps\r\n");

    SensorCalibration cal;
    RunCalibration(&imu, uart, &cal);

    AK8963_Handle_t mag;
    AK8963_Sample_t magnetic = {0};
    uint32_t last_mag_ms = 0U;
    HAL_StatusTypeDef mag_status = AK8963_Init(&mag, &imu);
    snprintf(msg, sizeof(msg), "AK8963 WIA=0x%02X HAL=%u stage=%s MST=0x%02X\r\n",
             (unsigned)mag.wia, (unsigned)mag_status, mag.init_stage,
             (unsigned)mag.last_mst_status);
    (void)UART_Print(uart, msg);
    if (mag_status == HAL_OK) {
        snprintf(msg, sizeof(msg), "AK8963 INIT OK ASA:%u,%u,%u; 16-bit 100Hz\r\n",
                 (unsigned)mag.asa[0], (unsigned)mag.asa[1], (unsigned)mag.asa[2]);
        (void)UART_Print(uart, msg);
    } else {
        HAL_StatusTypeDef stop = AK8963_Stop(&mag);
        snprintf(msg, sizeof(msg), "AK8963 INIT FAILED; six-axis fallback; cleanup HAL=%u\r\n", (unsigned)stop);
        (void)UART_Print(uart, msg);
    }
    AttitudeEstimator estimator;
    CalibrationWindow initial;
    Attitude_Reset(&estimator);
    SensorCal_WindowReset(&initial);
    uint32_t stable_for_mag = 0U;
    (void)UART_Print(uart, "ATT: keep still for initial zero reference (50 samples).\r\n");
    /* Clear any pending data-ready flag from initialization/logging. */
    uint8_t discarded = 0;
    (void)MPU9250_ReadRegister(&imu, MPU9250_REG_INT_STATUS, &discarded);

    for (;;)
    {
        status = WaitForDataReady(&imu);
        uint32_t sample_ms = HAL_GetTick();

        if (status == HAL_OK)
            status = MPU9250_ReadSample(&imu, &sample);

        if (status == HAL_OK)
        {
            uint32_t dt_ms = have_previous_sample ?
                             (uint32_t)(sample_ms - last_sample_ms) : 0U;
            last_sample_ms = sample_ms;
            have_previous_sample = 1U;
            sample_count++;
            float ac[3], gc[3];
            SensorCal_Apply(&cal, sample.accel_g, sample.gyro_dps, ac, gc);

            debug_mag_valid = 0U; /* fresh valid reading for this MPU event */
            if (mag_status == HAL_OK) {
                AK8963_Result result = AK8963_Read(&mag, &magnetic);
                if (result == AK8963_OK) {
                    debug_mag_x_ut = magnetic.imu_ut[0];
                    debug_mag_y_ut = magnetic.imu_ut[1];
                    debug_mag_z_ut = magnetic.imu_ut[2];
                    debug_mag_count++;
                    if (magnetic.st1 & 2U) debug_mag_overrun++;
                    last_mag_ms = sample_ms;
                    debug_mag_valid = 1U;
                } else if (result == AK8963_NOT_READY) debug_mag_not_ready++;
                else if (result == AK8963_OVERFLOW) debug_mag_overflow++;
                else debug_mag_errors++;
            }
            debug_mag_age_ms = debug_mag_count ? (uint32_t)(sample_ms-last_mag_ms) : UINT32_MAX;

            /* Calibration precedes fusion. No fabricated accel offsets. */
            const float *fresh_mag = debug_mag_valid ? magnetic.imu_ut : NULL;
            uint8_t clipped = 0U;
            for (int i=0; i<3; ++i) {
                if (sample.gyro_raw[i] >= 32760 || sample.gyro_raw[i] <= -32760)
                    clipped = 1U;
            }
            attitude_valid = 0U;
            attitude_accel_used = attitude_mag_used = 0U;
            if (clipped) attitude_clips++;
            if (!estimator.initialized) {
                if (clipped || dt_ms < 2U || dt_ms > 30U) SensorCal_WindowReset(&initial);
                else (void)SensorCal_Push(&initial, ac, gc, -1, 1);
                if (initial.n >= 50U && Attitude_Init(&estimator, initial.a_mean)) {
                    if (fresh_mag) (void)Attitude_SetMagReference(&estimator, fresh_mag);
                    attitude_valid = 1U;
                }
            } else if (clipped || dt_ms < 2U || dt_ms > 30U) {
                /* Do not integrate unknown motion during clipping or acquisition gaps. */
                if (dt_ms < 2U || dt_ms > 30U) attitude_gaps++;
                stable_for_mag = 0U;
            } else {
                float an2 = ac[0]*ac[0]+ac[1]*ac[1]+ac[2]*ac[2];
                float gn2 = gc[0]*gc[0]+gc[1]*gc[1]+gc[2]*gc[2];
                if (an2 >= 0.95f*0.95f && an2 <= 1.05f*1.05f && gn2 < 1.0f) {
                    if (stable_for_mag < 50U) stable_for_mag++;
                } else stable_for_mag = 0U;
                if (!estimator.mag_reference && stable_for_mag >= 50U && fresh_mag)
                    (void)Attitude_SetMagReference(&estimator, fresh_mag);
                float omega[3];
                for (int i=0; i<3; ++i) omega[i] = gc[i]*MPU9250_DEG_TO_RAD;
                if (Attitude_Update(&estimator, ac, omega, fresh_mag, (float)dt_ms*0.001f)) {
                    attitude_valid = 1U;
                    attitude_updates++;
                    attitude_accel_used = estimator.accel_used;
                    attitude_mag_used = estimator.mag_used;
                } else attitude_math_errors++;
            }
            attitude_mag_reference = estimator.mag_reference;
            if (attitude_valid && (sample_count % 4U) == 0U) {
                float a[3], r[3];
                Attitude_GetEuler(&estimator, a, r);
                absolute_roll_deg=a[0]; absolute_pitch_deg=a[1]; local_yaw_deg=a[2];
                roll_deg=r[0]; pitch_deg=r[1]; yaw_deg=r[2];
                trace_roll_mdeg=(int32_t)milli(r[0]);
                trace_pitch_mdeg=(int32_t)milli(r[1]);
                trace_yaw_mdeg=(int32_t)milli(r[2]);
            }

            /* Integer engineering units; avoids enabling float printf.
             * T/DT are host polling timestamps, not sensor timestamps. */
            if ((sample_count % LOG_INTERVAL_SAMPLES) == 0U)
            {
                if ((sample_count / LOG_INTERVAL_SAMPLES) % 3U == 0U) {
                    snprintf(msg,sizeof(msg),"RPY_MD:%ld,%ld,%ld V:%lu A:%lu M:%lu REF:%lu CL:%lu GAP:%lu ME:%lu T:%lu DT:%lu\r\n",
                             (long)trace_roll_mdeg,(long)trace_pitch_mdeg,(long)trace_yaw_mdeg,
                             (unsigned long)attitude_valid,(unsigned long)attitude_accel_used,
                             (unsigned long)attitude_mag_used,(unsigned long)attitude_mag_reference,
                             (unsigned long)attitude_clips,(unsigned long)attitude_gaps,
                             (unsigned long)attitude_math_errors,(unsigned long)sample_ms,(unsigned long)dt_ms);
                } else if (mag_status == HAL_OK && (sample_count / LOG_INTERVAL_SAMPLES) % 3U == 1U) {
                    /* Values in 0.1 uT to avoid float printf and long UART lines.
                     * Last accepted values are retained; AGE and count identify staleness. */
                    float x=debug_mag_x_ut,y=debug_mag_y_ut,z=debug_mag_z_ut;
                    snprintf(msg,sizeof(msg),"MAG_UT10:%ld,%ld,%ld B:%ld V:%lu M:%lu AGE:%lu E:%lu O:%lu NR:%lu D:%lu\r\n",
                             (long)(x*10.0f),(long)(y*10.0f),(long)(z*10.0f),
                             (long)(sqrtf(x*x+y*y+z*z)*10.0f),
                             (unsigned long)debug_mag_valid,(unsigned long)debug_mag_count,
                             (unsigned long)debug_mag_age_ms,(unsigned long)debug_mag_errors,
                             (unsigned long)debug_mag_overflow,(unsigned long)debug_mag_not_ready,
                             (unsigned long)debug_mag_overrun);
                } else {
                snprintf(msg, sizeof(msg),
                         "ACC_MG:%ld,%ld,%ld GYRO_MDPS:%ld,%ld,%ld N:%lu T:%lu DT:%lu ERR:%lu\r\n",
                         milli(ac[0]), milli(ac[1]), milli(ac[2]),
                         milli(gc[0]), milli(gc[1]), milli(gc[2]),
                         (unsigned long)sample_count,
                         (unsigned long)sample_ms,
                         (unsigned long)dt_ms,
                         (unsigned long)error_count);
                }
                (void)UART_Print(uart, msg);
            }
        }
        else
        {
            debug_mag_valid = 0U;
            attitude_valid = attitude_accel_used = attitude_mag_used = 0U;
            SensorCal_WindowReset(&initial);
            stable_for_mag = 0U;
            error_count++;
            uint32_t now = HAL_GetTick();

            /* Rate-limit logs if the sensor is disconnected or stops updating. */
            if (!have_logged_error || (uint32_t)(now - last_error_ms) >= 500U)
            {
                snprintf(msg, sizeof(msg),
                         "MPU9250 ACQUISITION ERROR: HAL=%u ERR=%lu\r\n",
                         (unsigned)status, (unsigned long)error_count);
                (void)UART_Print(uart, msg);
                last_error_ms = now;
                have_logged_error = 1U;
            }
            HAL_Delay(2U);
        }
    }
}
