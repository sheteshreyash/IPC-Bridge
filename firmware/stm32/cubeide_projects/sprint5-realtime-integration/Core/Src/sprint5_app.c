#include "s5_format.h"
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
enum { S5_START, S5_WARMUP, S5_CAL, S5_RUN, S5_IMU_FAIL };
typedef struct {
    S5Sample sample;
    const char *mag_stage; /* static driver string */
    uint32_t polls_failed, no_ready, bursts_failed, run_failed, spi_error;
    uint8_t mag_status, mst, stop_status, retry, last_hal, last_int;
    uint32_t cal_gap, cal_io, cal_reject;
    uint8_t aux[5], aux_mask;
    uint8_t regs[5], read_mask;
    uint32_t state, stable, errors, drops, mag_count, mag_nr, mag_err, mag_overflow, mag_overrun, dt_ms;
    uint32_t stack_words, accepted;
    float bias_dps[3];
    uint8_t who, wia, mag_online, gyro_cal, sample_valid;
} SensorReport;
volatile float roll_deg,pitch_deg,yaw_deg;
volatile int32_t trace_roll_mdeg,trace_pitch_mdeg,trace_yaw_mdeg;
volatile uint32_t attitude_valid, sprint5_fault, sprint5_epoch;
volatile uint32_t sprint5_sensor_stack_words,sprint5_attitude_stack_words,sprint5_debug_stack_words,sprint5_led_stack_words;
static long milli(float x) { return (long)(x*1000.0f+(x>=0?0.5f:-0.5f)); }
static void fault(uint32_t code) { sprint5_fault=code; HAL_GPIO_WritePin(LD3_RED_GPIO_Port,LD3_RED_Pin,GPIO_PIN_SET); Error_Handler(); }
void vApplicationStackOverflowHook(TaskHandle_t task,char *name) { (void)task; (void)name; fault(1); }
void vApplicationMallocFailedHook(void) { fault(2); }
/* CYCCNT differences are unsigned. The debug task samples once per second.
 * ISR cycles are charged to the interrupted task, including idle. */
static volatile uint32_t last_switch, idle_cycles, peak_fusion;
static volatile int was_idle;
void S5_SwitchIn(int idle) {
    uint32_t now=DWT->CYCCNT;
    if (was_idle) idle_cycles+=now-last_switch;
    last_switch=now;
    was_idle=idle;
}
int Sprint5_Init(void) {
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    ordered=xQueueCreate(8,sizeof(S5Sample));
    sensor_latest=xQueueCreate(1,sizeof(SensorReport));
    attitude_latest=xQueueCreate(1,sizeof(S5Attitude));
    if (!ordered || !sensor_latest || !attitude_latest) return 0;
    return S5_IpcInit();
}
static void publish(SensorReport *r) {
    r->stack_words=(uint32_t)uxTaskGetStackHighWaterMark(NULL);
    sprint5_sensor_stack_words=r->stack_words;
    (void)xQueueOverwrite(sensor_latest,r);
}
static HAL_StatusTypeDef wait_ready(MPU9250_Handle_t *imu,SensorReport *r) {
    uint32_t begin=HAL_GetTick();
    do {
        uint8_t flags=0;
        HAL_StatusTypeDef st=MPU9250_ReadRegister(imu,MPU9250_REG_INT_STATUS,&flags);
        if (st!=HAL_OK) { r->polls_failed++; return st; }
        r->last_int=flags;
        if (flags&MPU9250_DATA_READY_MASK) return HAL_OK;
        (void)osDelay(1); /* block, not HAL busy-wait */
    } while ((uint32_t)(HAL_GetTick()-begin)<100U);
    r->no_ready++;
    return HAL_TIMEOUT;
}
/* Sensor task only. Preserve the first failure snapshot across restart.
 * A clear mask bit means the corresponding register read failed. */
static void snapshot(MPU9250_Handle_t *imu,SensorReport *r) {
    static const uint8_t regs[]={MPU9250_WHO_AM_I_REG, MPU9250_REG_PWR_MGMT_1,
        MPU9250_REG_INT_ENABLE, MPU9250_REG_USER_CTRL, MPU9250_REG_SMPLRT_DIV};
    for (unsigned j=0;j<sizeof regs;j++)
        if (MPU9250_ReadRegister(imu,regs[j],&r->regs[j])==HAL_OK)
            r->read_mask|=(uint8_t)(1U<<j);
}
static HAL_StatusTypeDef acquire(MPU9250_Handle_t *imu,SensorReport *r,
                                 MPU9250_Sample_t *raw,uint32_t *ms) {
    HAL_StatusTypeDef st=wait_ready(imu,r);
    *ms=HAL_GetTick();
    if (st==HAL_OK) {
        st=MPU9250_ReadSample(imu,raw);
        if (st!=HAL_OK) r->bursts_failed++;
    }
    if (st!=HAL_OK) {
        r->last_hal=(uint8_t)st;
        r->spi_error=HAL_SPI_GetError(imu->hspi);
    }
    return st;
}
void Sprint5_SensorTask(void *arg) {
    (void)arg;
    MPU9250_Handle_t imu={.hspi=&hspi3,.cs_port=MPU_CS_GPIO_Port,.cs_pin=MPU_CS_Pin};
    SensorReport r={0}; SensorCalibration cal; CalibrationWindow window;
    r.stop_status=255U;
    r.mag_status=255U;
restart:
    r.state=S5_START; r.gyro_cal=0; r.stable=0; r.mag_online=0;
    for (int j=0;j<3;j++) r.bias_dps[j]=0;
    SensorCal_Reset(&cal); SensorCal_WindowReset(&window);
    publish(&r);
    if (MPU9250_Init(&imu,&r.who)!=HAL_OK) {
        r.state=S5_IMU_FAIL; r.errors++; publish(&r);
        for (;;) (void)osDelay(500);
    }
    r.state=S5_WARMUP; publish(&r); (void)osDelay(3000);
    AK8963_Handle_t mag={0}; AK8963_Sample_t m;
    if (!r.retry) {
        r.mag_status=(uint8_t)AK8963_Init(&mag,&imu);
        r.mag_online=(r.mag_status==HAL_OK); r.wia=mag.wia;
        r.mag_stage=mag.init_stage; r.mst=mag.last_mst_status;
        if (!r.mag_online) {
            r.mag_err++;
            /* Sample before Stop disables the master. The one-shot driver
             * has already cleared SLV4_CTRL on timeout. */
            static const uint8_t aux_regs[]={MPU9250_REG_USER_CTRL,0x24U,
                MPU9250_REG_INT_PIN_CFG,0x31U,0x32U};
            for(unsigned i=0;i<sizeof aux_regs;i++)
                if(MPU9250_ReadRegister(&imu,aux_regs[i],&r.aux[i])==HAL_OK)
                    r.aux_mask|=(uint8_t)(1U<<i);
            r.stop_status=(uint8_t)AK8963_Stop(&mag);
            /* Stop verified register writes only. Restore the full known MPU
             * configuration before attempting the stationary window. */
            snapshot(&imu,&r);
            r.retry=1;
            goto restart;
        }
    }
    uint8_t discarded; (void)MPU9250_ReadRegister(&imu,MPU9250_REG_INT_STATUS,&discarded);
    r.state=S5_CAL; publish(&r);
    unsigned consecutive_failures=0;
    uint32_t prev=0; uint8_t have_prev=0;
    for (;;) {
        MPU9250_Sample_t raw;
        uint32_t ms; HAL_StatusTypeDef st=acquire(&imu,&r,&raw,&ms);
        if (st!=HAL_OK) {
            r.errors++; r.cal_io++;
            SensorCal_WindowReset(&window);
            r.stable=0; have_prev=0;
            if (++consecutive_failures>=3U) {
                if (!r.retry) {
                    snapshot(&imu,&r);
                    r.stop_status=(uint8_t)AK8963_Stop(&mag);
                    r.retry=1;
                    goto restart;
                }
                r.state=S5_IMU_FAIL; publish(&r);
                for (;;) (void)osDelay(500);
            }
            publish(&r); (void)osDelay(2); continue;
        }
        consecutive_failures=0;
        if (have_prev && (uint32_t)(ms-prev)>20U) {
            r.cal_gap++; SensorCal_WindowReset(&window);
        }
        if (!SensorCal_Push(&window,raw.accel_g,raw.gyro_dps,-1,1)) r.cal_reject++;
        prev=ms; have_prev=1; r.stable=window.n; publish(&r);
        if (SensorCal_SetGyro(&cal,&window)) break;
    }
    r.gyro_cal=1;
    for (int i=0;i<3;i++) r.bias_dps[i]=cal.gyro_bias_dps[i];
    r.state=S5_RUN; have_prev=0; publish(&r);
    for (;;) {
        MPU9250_Sample_t raw;
        uint32_t ms; HAL_StatusTypeDef st=acquire(&imu,&r,&raw,&ms);
        if (st!=HAL_OK) {
            r.errors++; r.sample.seq++; r.sample_valid=0;
            if (++r.run_failed==1U && !r.retry) snapshot(&imu,&r);
            publish(&r);
            /* One fresh gyro calibration, only before the first good sample.
             * Never restart automatically in a working measurement epoch. */
            if (!r.retry && !r.accepted && r.run_failed>=3U) {
                r.retry=1;
                goto restart;
            }
            (void)osDelay(2); continue;
        }
        S5Sample s={0}; s.seq=r.sample.seq+1U; s.ms=ms;
        r.dt_ms=have_prev?ms-prev:0U; prev=ms; have_prev=1;
        SensorCal_Apply(&cal,raw.accel_g,raw.gyro_dps,s.accel,s.gyro);
        for (int i=0;i<3;i++) if (raw.gyro_raw[i]>=32760 || raw.gyro_raw[i]<=-32760) s.clipped=1;
        if (r.mag_online) {
            AK8963_Result result=AK8963_Read(&mag,&m);
            if (result==AK8963_OK) {
                for (int i=0;i<3;i++) s.mag[i]=m.imu_ut[i];
                s.mag_valid=1; r.mag_count++; if (m.st1&2U) r.mag_overrun++;
            } else if (result==AK8963_NOT_READY) r.mag_nr++;
            else if (result==AK8963_OVERFLOW) r.mag_overflow++;
            else r.mag_err++;
        }
        int rail=s.clipped;
        for (int i=0;i<3;i++)
            if (raw.accel_raw[i]>=32760 || raw.accel_raw[i]<=-32760) rail=1;
        s.clipped=(uint8_t)rail;
        if (xQueueSend(ordered,&s,0)!=pdPASS) r.drops++;
        S5_IpcPublish(s.seq,s.ms,s.accel,s.gyro,rail);
        r.sample=s; r.accepted++; r.sample_valid=1; publish(&r);
    }
}
void Sprint5_AttitudeTask(void *arg) {
    (void)arg; static S5Fusion f; S5Sample s; S5Fusion_Init(&f);
    for (;;) {
        if (xQueueReceive(ordered,&s,pdMS_TO_TICKS(100))==pdPASS) {
            uint32_t start=DWT->CYCCNT;
            S5Fusion_Push(&f,&s);
            uint32_t elapsed=DWT->CYCCNT-start;
            if (elapsed>peak_fusion) peak_fusion=elapsed;
        }
        else { if (f.have_prev) f.out.gaps++; S5Fusion_Invalidate(&f); }
        attitude_valid=f.out.valid; sprint5_epoch=f.out.epoch;
        if (f.out.valid) {
            roll_deg=f.out.rpy[0]; pitch_deg=f.out.rpy[1]; yaw_deg=f.out.rpy[2];
            trace_roll_mdeg=(int32_t)milli(f.out.rpy[0]); trace_pitch_mdeg=(int32_t)milli(f.out.rpy[1]); trace_yaw_mdeg=(int32_t)milli(f.out.rpy[2]);
        }
        sprint5_attitude_stack_words=(uint32_t)uxTaskGetStackHighWaterMark(NULL);
        (void)xQueueOverwrite(attitude_latest,&f.out);
    }
}
void Sprint5_DebugTask(void *arg) {
    (void)arg; SensorReport r; S5Attitude a; char line[384]; unsigned report_count=0;
    uint32_t run_start=0; unsigned started=0,slow=0;
    const char hello[]="\r\n=== SPRINT 5 M6 PROFILE RTOS SPI1 REAL 36B ATT v1 ===\r\n";
    (void)HAL_UART_Transmit(&huart3,(uint8_t*)hello,sizeof(hello)-1U,100);
    for (;;) {
        r=(SensorReport){0}; a=(S5Attitude){0};
        (void)xQueuePeek(sensor_latest,&r,0); (void)xQueuePeek(attitude_latest,&a,0);
        uint32_t now=HAL_GetTick();
        if(!started && r.state==S5_RUN && r.sample_valid) {
            started=1; run_start=now;
        }
        if(started && now-run_start>=60000U) slow=1;
        unsigned v=(unsigned)(a.valid && r.sample_valid && (uint32_t)(now-a.ms)<=100U);
        sprint5_debug_stack_words=(uint32_t)uxTaskGetStackHighWaterMark(NULL);
        int len=snprintf(line,sizeof(line),"S5 STATE:%lu WHO:%02X WIA:%02X CAL:%lu G:%u MAG:%u N:%lu SEQ:%lu SV:%u DT:%lu ERR:%lu QDROP:%lu M:%lu MR:%u A:%u MV:%u V:%u EPOCH:%lu GAP:%lu CL:%lu ME:%lu ACC_MG:%ld,%ld,%ld GYRO_MDPS:%ld,%ld,%ld RPY_MD:%ld,%ld,%ld ASEQ:%lu\r\n",
            (unsigned long)r.state,(unsigned)r.who,(unsigned)r.wia,(unsigned long)r.stable,(unsigned)r.gyro_cal,(unsigned)r.mag_online,(unsigned long)r.accepted,(unsigned long)r.sample.seq,(unsigned)r.sample_valid,(unsigned long)r.dt_ms,(unsigned long)r.errors,(unsigned long)r.drops,(unsigned long)r.mag_count,(unsigned)a.mag_reference,(unsigned)a.accel_used,(unsigned)a.mag_used,v,(unsigned long)a.epoch,(unsigned long)a.gaps,(unsigned long)a.clips,(unsigned long)a.math_errors,
            milli(r.sample.accel[0]),milli(r.sample.accel[1]),milli(r.sample.accel[2]),milli(r.sample.gyro[0]),milli(r.sample.gyro[1]),milli(r.sample.gyro[2]),milli(a.rpy[0]),milli(a.rpy[1]),milli(a.rpy[2]),(unsigned long)a.seq);
        if (len>0 && len<(int)sizeof(line)) (void)HAL_UART_Transmit(&huart3,(uint8_t*)line,(uint16_t)len,100);
        /* One queued snapshot supplies both filters and the magnetic sample. */
        static unsigned long frame;
        len=format_att(line,sizeof(line),&a,v,frame++);
        if (len>0 && len<(int)sizeof(line))
            (void)HAL_UART_Transmit(&huart3,(uint8_t*)line,(uint16_t)len,100);
        if (++report_count%5U==0U) {
            len=snprintf(line,sizeof(line),"S5_HEALTH HEAP:%lu MINHEAP:%lu STACK_W:%lu,%lu,%lu,%lu MAG_UT10:%ld,%ld,%ld MAGV:%u NR:%lu MO:%lu ME:%lu D:%lu BIAS_MDPS:%ld,%ld,%ld\r\n",
                (unsigned long)xPortGetFreeHeapSize(),(unsigned long)xPortGetMinimumEverFreeHeapSize(),
                (unsigned long)r.stack_words,(unsigned long)sprint5_attitude_stack_words,(unsigned long)sprint5_debug_stack_words,(unsigned long)sprint5_led_stack_words,
                (long)(r.sample.mag[0]*10.0f),(long)(r.sample.mag[1]*10.0f),(long)(r.sample.mag[2]*10.0f),(unsigned)(r.sample_valid && r.sample.mag_valid),
                (unsigned long)r.mag_nr,(unsigned long)r.mag_overflow,(unsigned long)r.mag_err,(unsigned long)r.mag_overrun,
                milli(r.bias_dps[0]),milli(r.bias_dps[1]),milli(r.bias_dps[2]));
            if (len>0 && len<(int)sizeof(line)) (void)HAL_UART_Transmit(&huart3,(uint8_t*)line,(uint16_t)len,100);
            static uint32_t prev_cycles,prev_idle;
            taskENTER_CRITICAL();
            uint32_t end=DWT->CYCCNT, idle=idle_cycles, peak=peak_fusion;
            peak_fusion=0;
            taskEXIT_CRITICAL();
            len=snprintf(line,sizeof(line),"S5_PERF HZ:%lu CYC:%lu IDLE:%lu FUSION_MAX:%lu DELAY_MS:%u RUN_MS:%lu\r\n",
                (unsigned long)SystemCoreClock,(unsigned long)(end-prev_cycles),
                (unsigned long)(idle-prev_idle),(unsigned long)peak,
                slow?1000U:200U,(unsigned long)(started?now-run_start:0U));
            prev_cycles=end; prev_idle=idle;
            if (len>0 && len<(int)sizeof(line))
                (void)HAL_UART_Transmit(&huart3,(uint8_t*)line,(uint16_t)len,100);
            len=snprintf(line,sizeof(line),
                "S5_DIAG AK:[%s] RC:%u MST:%02X STOP:%u RETRY:%u POLL:%lu DRDY_TO:%lu BURST:%lu RUNERR:%lu HAL:%u SPI3:%08lx INT:%02X MASK:%02X FIRST_WHO_PWR_IE_UC_DIV:%02X,%02X,%02X,%02X,%02X CAL_IO:%lu CAL_GAP:%lu CAL_REJ:%lu AUX_MASK:%02X UC_MST_PIN_ADDR_REG:%02X,%02X,%02X,%02X,%02X\r\n",
                r.mag_stage?r.mag_stage:"pending",(unsigned)r.mag_status,(unsigned)r.mst,
                (unsigned)r.stop_status,(unsigned)r.retry,(unsigned long)r.polls_failed,
                (unsigned long)r.no_ready,(unsigned long)r.bursts_failed,(unsigned long)r.run_failed,
                (unsigned)r.last_hal,(unsigned long)r.spi_error,(unsigned)r.last_int,(unsigned)r.read_mask,
                (unsigned)r.regs[0],(unsigned)r.regs[1],(unsigned)r.regs[2],(unsigned)r.regs[3],(unsigned)r.regs[4],
                (unsigned long)r.cal_io,(unsigned long)r.cal_gap,(unsigned long)r.cal_reject,(unsigned)r.aux_mask,
                (unsigned)r.aux[0],(unsigned)r.aux[1],(unsigned)r.aux[2],
                (unsigned)r.aux[3],(unsigned)r.aux[4]);
            if (len>0 && len<(int)sizeof(line))
                (void)HAL_UART_Transmit(&huart3,(uint8_t*)line,(uint16_t)len,100);
            len=S5_IpcReport(line,sizeof(line));
            if (len>0 && len<(int)sizeof(line)) (void)HAL_UART_Transmit(&huart3,(uint8_t*)line,(uint16_t)len,100);
        }
        (void)osDelay(slow?1000U:200U);
    }
}
void Sprint5_LedTask(void *arg) {
    (void)arg;
    for (;;) {
        HAL_GPIO_TogglePin(LD1_GREEN_GPIO_Port,LD1_GREEN_Pin);
        sprint5_led_stack_words=(uint32_t)uxTaskGetStackHighWaterMark(NULL);
        (void)osDelay(500);
    }
}
