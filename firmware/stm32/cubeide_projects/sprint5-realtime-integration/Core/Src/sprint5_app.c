#include "sprint5_app.h"
#include "s5_ipc.h"
#include "s5_attitude.h"
#include "main.h"
#include "mpu9250.h"
#include "ak8963.h"
#include "cmsis_os.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include <stdio.h>
#include <math.h>
extern SPI_HandleTypeDef hspi3;
extern UART_HandleTypeDef huart3;
/* Queue copies whole structures; no pointers to task-local data cross tasks. */
static QueueHandle_t ordered, sensor_latest, attitude_latest;
enum
{
    S5_START,
    S5_WARMUP,
    S5_CAL,
    S5_RUN,
    S5_IMU_FAIL
};
typedef struct
{
    S5Sample sample;
    uint32_t state, stable, errors, drops, mag_count, mag_nr, mag_err, mag_overflow, mag_overrun, dt_ms;
    uint32_t stack_words, accepted;
    float bias_dps[3];
    uint8_t who, wia, mag_online, gyro_cal, sample_valid;
} SensorReport;
volatile float roll_deg, pitch_deg, yaw_deg;
volatile int32_t trace_roll_mdeg, trace_pitch_mdeg, trace_yaw_mdeg;
volatile uint32_t attitude_valid, sprint5_fault, sprint5_epoch;
volatile uint32_t sprint5_sensor_stack_words, sprint5_attitude_stack_words, sprint5_debug_stack_words, sprint5_led_stack_words;
static long milli(float x) { return (long)(x * 1000.0f + (x >= 0 ? 0.5f : -0.5f)); }
static void fault(uint32_t code)
{
    sprint5_fault = code;
    HAL_GPIO_WritePin(LD3_RED_GPIO_Port, LD3_RED_Pin, GPIO_PIN_SET);
    Error_Handler();
}
void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    (void)name;
    fault(1);
}
void vApplicationMallocFailedHook(void) { fault(2); }
int Sprint5_Init(void)
{
    ordered = xQueueCreate(8, sizeof(S5Sample));
    sensor_latest = xQueueCreate(1, sizeof(SensorReport));
    attitude_latest = xQueueCreate(1, sizeof(S5Attitude));
    if (!ordered || !sensor_latest || !attitude_latest)
        return 0;
    return 1;
}
static void publish(SensorReport *r)
{
    r->stack_words = (uint32_t)uxTaskGetStackHighWaterMark(NULL);
    sprint5_sensor_stack_words = r->stack_words;
    (void)xQueueOverwrite(sensor_latest, r);
}
static HAL_StatusTypeDef wait_ready(MPU9250_Handle_t *imu)
{
    uint32_t begin = HAL_GetTick();
    do
    {
        uint8_t flags = 0;
        HAL_StatusTypeDef st = MPU9250_ReadRegister(imu, MPU9250_REG_INT_STATUS, &flags);
        if (st != HAL_OK)
            return st;
        if (flags & MPU9250_DATA_READY_MASK)
            return HAL_OK;
        (void)osDelay(1); /* block, not HAL busy-wait */
    } while ((uint32_t)(HAL_GetTick() - begin) < 100U);
    return HAL_TIMEOUT;
}
void Sprint5_SensorTask(void *arg)
{
    (void)arg;
    MPU9250_Handle_t imu = {.hspi = &hspi3, .cs_port = MPU_CS_GPIO_Port, .cs_pin = MPU_CS_Pin};
    SensorReport r = {0};
    SensorCalibration cal;
    CalibrationWindow window;
    SensorCal_Reset(&cal);
    SensorCal_WindowReset(&window);
    publish(&r);
    if (MPU9250_Init(&imu, &r.who) != HAL_OK)
    {
        r.state = S5_IMU_FAIL;
        r.errors++;
        publish(&r);
        for (;;)
            (void)osDelay(500);
    }
    r.state = S5_WARMUP;
    publish(&r);
    (void)osDelay(3000);
    r.state = S5_CAL;
    publish(&r);
    uint32_t prev = 0;
    uint8_t have_prev = 0;
    for (;;)
    {
        MPU9250_Sample_t raw;
        HAL_StatusTypeDef st = wait_ready(&imu);
        uint32_t ms = HAL_GetTick();
        if (st == HAL_OK)
            st = MPU9250_ReadSample(&imu, &raw);
        if (st != HAL_OK || (have_prev && (uint32_t)(ms - prev) > 20U))
            SensorCal_WindowReset(&window);
        if (st == HAL_OK)
            (void)SensorCal_Push(&window, raw.accel_g, raw.gyro_dps, -1, 1);
        else
        {
            r.errors++;
            (void)osDelay(2);
        }
        prev = ms;
        have_prev = 1;
        r.stable = window.n;
        publish(&r);
        if (SensorCal_SetGyro(&cal, &window))
            break;
    }
    r.gyro_cal = 1;
    for (int i = 0; i < 3; i++)
        r.bias_dps[i] = cal.gyro_bias_dps[i];
    AK8963_Handle_t mag = {0};
    AK8963_Sample_t m;
    r.mag_online = (AK8963_Init(&mag, &imu) == HAL_OK);
    r.wia = mag.wia;
    if (!r.mag_online)
    {
        r.mag_err++;
        (void)AK8963_Stop(&mag);
    }
    uint8_t discarded;
    (void)MPU9250_ReadRegister(&imu, MPU9250_REG_INT_STATUS, &discarded);
    r.state = S5_RUN;
    have_prev = 0;
    publish(&r);
    for (;;)
    {
        MPU9250_Sample_t raw;
        HAL_StatusTypeDef st = wait_ready(&imu);
        uint32_t ms = HAL_GetTick();
        if (st == HAL_OK)
            st = MPU9250_ReadSample(&imu, &raw);
        if (st != HAL_OK)
        {
            r.errors++;
            r.sample.seq++;
            r.sample_valid = 0;
            publish(&r);
            (void)osDelay(2);
            continue;
        }
        S5Sample s = {0};
        s.seq = r.sample.seq + 1U;
        s.ms = ms;
        r.dt_ms = have_prev ? ms - prev : 0U;
        prev = ms;
        have_prev = 1;
        SensorCal_Apply(&cal, raw.accel_g, raw.gyro_dps, s.accel, s.gyro);
        for (int i = 0; i < 3; i++)
            if (raw.gyro_raw[i] >= 32760 || raw.gyro_raw[i] <= -32760)
                s.clipped = 1;
        if (r.mag_online)
        {
            AK8963_Result result = AK8963_Read(&mag, &m);
            if (result == AK8963_OK)
            {
                for (int i = 0; i < 3; i++)
                    s.mag[i] = m.imu_ut[i];
                s.mag_valid = 1;
                r.mag_count++;
                if (m.st1 & 2U)
                    r.mag_overrun++;
            }
            else if (result == AK8963_NOT_READY)
                r.mag_nr++;
            else if (result == AK8963_OVERFLOW)
                r.mag_overflow++;
            else
                r.mag_err++;
        }
        if (xQueueSend(ordered, &s, 0) != pdPASS)
            r.drops++;
        r.sample = s;
        r.accepted++;
        r.sample_valid = 1;
        publish(&r);
    }
}
void Sprint5_AttitudeTask(void *arg)
{
    (void)arg;
    S5Fusion f;
    S5Sample s;
    S5Fusion_Init(&f);
    for (;;)
    {
        if (xQueueReceive(ordered, &s, pdMS_TO_TICKS(100)) == pdPASS)
            S5Fusion_Push(&f, &s);
        else
        {
            if (f.have_prev)
                f.out.gaps++;
            S5Fusion_Invalidate(&f);
        }
        attitude_valid = f.out.valid;
        sprint5_epoch = f.out.epoch;
        if (f.out.valid)
        {
            roll_deg = f.out.rpy[0];
            pitch_deg = f.out.rpy[1];
            yaw_deg = f.out.rpy[2];
            trace_roll_mdeg = (int32_t)milli(f.out.rpy[0]);
            trace_pitch_mdeg = (int32_t)milli(f.out.rpy[1]);
            trace_yaw_mdeg = (int32_t)milli(f.out.rpy[2]);
        }
        sprint5_attitude_stack_words = (uint32_t)uxTaskGetStackHighWaterMark(NULL);
        (void)xQueueOverwrite(attitude_latest, &f.out);
    }
}
void Sprint5_DebugTask(void *arg)
{
    (void)arg;
    SensorReport r;
    S5Attitude a;
    char line[384];
    unsigned report_count = 0;
    const char hello[] = "\r\n=== SPRINT 5 M2 RTOS; SPI1 DUMMY 36B ===\r\n";
    (void)HAL_UART_Transmit(&huart3, (uint8_t *)hello, sizeof(hello) - 1U, 100);
    for (;;)
    {
        r = (SensorReport){0};
        a = (S5Attitude){0};
        (void)xQueuePeek(sensor_latest, &r, 0);
        (void)xQueuePeek(attitude_latest, &a, 0);
        uint32_t now = HAL_GetTick();
        unsigned v = (unsigned)(a.valid && r.sample_valid && (uint32_t)(now - a.ms) <= 100U);
        sprint5_debug_stack_words = (uint32_t)uxTaskGetStackHighWaterMark(NULL);
        int len = snprintf(line, sizeof(line), "S5 STATE:%lu WHO:%02X WIA:%02X CAL:%lu G:%u MAG:%u N:%lu SEQ:%lu SV:%u DT:%lu ERR:%lu QDROP:%lu M:%lu MR:%u A:%u MV:%u V:%u EPOCH:%lu GAP:%lu CL:%lu ME:%lu ACC_MG:%ld,%ld,%ld GYRO_MDPS:%ld,%ld,%ld RPY_MD:%ld,%ld,%ld ASEQ:%lu\r\n",
                           (unsigned long)r.state, (unsigned)r.who, (unsigned)r.wia, (unsigned long)r.stable, (unsigned)r.gyro_cal, (unsigned)r.mag_online, (unsigned long)r.accepted, (unsigned long)r.sample.seq, (unsigned)r.sample_valid, (unsigned long)r.dt_ms, (unsigned long)r.errors, (unsigned long)r.drops, (unsigned long)r.mag_count, (unsigned)a.mag_reference, (unsigned)a.accel_used, (unsigned)a.mag_used, v, (unsigned long)a.epoch, (unsigned long)a.gaps, (unsigned long)a.clips, (unsigned long)a.math_errors,
                           milli(r.sample.accel[0]), milli(r.sample.accel[1]), milli(r.sample.accel[2]), milli(r.sample.gyro[0]), milli(r.sample.gyro[1]), milli(r.sample.gyro[2]), milli(a.rpy[0]), milli(a.rpy[1]), milli(a.rpy[2]), (unsigned long)a.seq);
        if (len > 0 && len < (int)sizeof(line))
            (void)HAL_UART_Transmit(&huart3, (uint8_t *)line, (uint16_t)len, 100);
        if (++report_count % 5U == 0U)
        {
            len = snprintf(line, sizeof(line), "S5_HEALTH HEAP:%lu MINHEAP:%lu STACK_W:%lu,%lu,%lu,%lu MAG_UT10:%ld,%ld,%ld MAGV:%u NR:%lu MO:%lu ME:%lu D:%lu BIAS_MDPS:%ld,%ld,%ld\r\n",
                           (unsigned long)xPortGetFreeHeapSize(), (unsigned long)xPortGetMinimumEverFreeHeapSize(),
                           (unsigned long)r.stack_words, (unsigned long)sprint5_attitude_stack_words, (unsigned long)sprint5_debug_stack_words, (unsigned long)sprint5_led_stack_words,
                           (long)(r.sample.mag[0] * 10.0f), (long)(r.sample.mag[1] * 10.0f), (long)(r.sample.mag[2] * 10.0f), (unsigned)(r.sample_valid && r.sample.mag_valid),
                           (unsigned long)r.mag_nr, (unsigned long)r.mag_overflow, (unsigned long)r.mag_err, (unsigned long)r.mag_overrun,
                           milli(r.bias_dps[0]), milli(r.bias_dps[1]), milli(r.bias_dps[2]));
            if (len > 0 && len < (int)sizeof(line))
                (void)HAL_UART_Transmit(&huart3, (uint8_t *)line, (uint16_t)len, 100);
            len = S5_IpcReport(line, sizeof(line));
            if (len > 0 && len < (int)sizeof(line))
                (void)HAL_UART_Transmit(&huart3, (uint8_t *)line, (uint16_t)len, 100);
        }
        (void)osDelay(200);
    }
}
void Sprint5_LedTask(void *arg)
{
    (void)arg;
    for (;;)
    {
        HAL_GPIO_TogglePin(LD1_GREEN_GPIO_Port, LD1_GREEN_Pin);
        sprint5_led_stack_words = (uint32_t)uxTaskGetStackHighWaterMark(NULL);
        (void)osDelay(500);
    }
}
