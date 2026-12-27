/*
 * ak8963.c
 *
 *  Created on: Dec 10, 2026
 *      Author: msi_katana_12
 */

#include "ak8963.h"
#include <stddef.h>

#define MST_CTRL 0x24U
#define SLV0_ADDR 0x25U
#define SLV0_REG 0x26U
#define SLV0_CTRL 0x27U
#define SLV4_ADDR 0x31U
#define SLV4_REG 0x32U
#define SLV4_DO 0x33U
#define SLV4_CTRL 0x34U
#define SLV4_DI 0x35U
#define MST_STATUS 0x36U
#define EXT_SENS_DATA_00 0x49U
#define MST_DELAY_CTRL 0x67U
#define MAG_ADDR 0x0CU
#define MAG_WIA 0x00U
#define MAG_ST1 0x02U
#define MAG_CNTL1 0x0AU
#define MAG_CNTL2 0x0BU
#define MAG_ASAX 0x10U
#define MAG_EXPECTED_ID 0x48U
#define MAG_SLV4_TIMEOUT_MS 100U
#define MST_CLK_400KHZ 0x0DU
#define MST_WAIT_FOR_ES 0x40U

/* SLV4 is a one-shot auxiliary I2C transaction. SLV0 is reserved for streaming. */
static HAL_StatusTypeDef transfer(AK8963_Handle_t *m, uint8_t reg,
                                  uint8_t read, uint8_t *data)
{
    MPU9250_Handle_t *d=m->imu;
    HAL_StatusTypeDef s;
    uint8_t flags;
    if ((s=MPU9250_WriteRegister(d,SLV4_CTRL,0U))!=HAL_OK) return s;
    if ((s=MPU9250_WriteRegister(d,SLV4_ADDR,MAG_ADDR | (read?0x80U:0U)))!=HAL_OK) return s;
    if ((s=MPU9250_WriteRegister(d,SLV4_REG,reg))!=HAL_OK) return s;
    if (!read && (s=MPU9250_WriteRegister(d,SLV4_DO,*data))!=HAL_OK) return s;
    /* Clear previous DONE/NACK flags before launching a new transaction. */
    if ((s=MPU9250_ReadRegister(d,MST_STATUS,&flags))!=HAL_OK) return s;
    if ((s=MPU9250_WriteRegister(d,SLV4_CTRL,0x80U))!=HAL_OK) return s;
    uint32_t start=HAL_GetTick();
    do {
        s=MPU9250_ReadRegister(d,MST_STATUS,&flags);
        if (s!=HAL_OK) break;
        m->last_mst_status=flags;
        if (flags & 0x30U) { s=HAL_ERROR; break; } /* LOST_ARB or SLV4_NACK */
        if (flags & 0x40U) {
            if (read) return MPU9250_ReadRegister(d,SLV4_DI,data);
            return HAL_OK;
        }
        HAL_Delay(1U);
        s=HAL_TIMEOUT;
    } while ((uint32_t)(HAL_GetTick()-start)<MAG_SLV4_TIMEOUT_MS);
    (void)MPU9250_WriteRegister(d,SLV4_CTRL,0U);
    return s;
}

static HAL_StatusTypeDef mag_write(AK8963_Handle_t *m,uint8_t reg,uint8_t v)
{
    HAL_StatusTypeDef s=transfer(m,reg,0U,&v);
    if (s==HAL_OK) HAL_Delay(2U); /* >100 us mode-change requirement */
    return s;
}

static HAL_StatusTypeDef write_verify(MPU9250_Handle_t *d,uint8_t reg,uint8_t val,uint8_t mask)
{
    uint8_t got=0;
    HAL_StatusTypeDef s=MPU9250_WriteRegister(d,reg,val);
    if (s!=HAL_OK) return s;
    s=MPU9250_ReadRegister(d,reg,&got);
    if (s!=HAL_OK) return s;
    return ((got&mask)==(val&mask)) ? HAL_OK : HAL_ERROR;
}

HAL_StatusTypeDef AK8963_Stop(AK8963_Handle_t *m)
{
    if (!m || !m->imu) return HAL_ERROR;
    m->ready=0U;
    /* Best-effort disable of auxiliary polling; preserve host SPI interface. */
    HAL_StatusTypeDef a=write_verify(m->imu,SLV0_CTRL,0U,0x80U);
    HAL_StatusTypeDef b=MPU9250_WriteRegister(m->imu,SLV4_CTRL,0U);
    HAL_StatusTypeDef c=write_verify(m->imu,MST_CTRL,0U,0x40U);
    HAL_StatusTypeDef d=write_verify(m->imu,MPU9250_REG_USER_CTRL,0x10U,0x30U);
    return (a==HAL_OK && b==HAL_OK && c==HAL_OK && d==HAL_OK)?HAL_OK:HAL_ERROR;
}

HAL_StatusTypeDef AK8963_Init(AK8963_Handle_t *m,MPU9250_Handle_t *d)
{
    if (!m || !d) return HAL_ERROR;
    *m=(AK8963_Handle_t){0}; m->imu=d;
    HAL_StatusTypeDef s;
    uint8_t mode;
#define TRY(stage,expr) do { m->init_stage=(stage); s=(expr); if(s!=HAL_OK) return s; } while(0)
    TRY("disable SLV0",write_verify(d,SLV0_CTRL,0U,0x80U));
    TRY("disable SLV4",MPU9250_WriteRegister(d,SLV4_CTRL,0U));
    TRY("disable bypass",write_verify(d,MPU9250_REG_INT_PIN_CFG,0x20U,0x32U));
    TRY("aux clock",write_verify(d,MST_CTRL,MST_CLK_400KHZ,0x4FU));
    TRY("aux master enable",write_verify(d,MPU9250_REG_USER_CTRL,0x30U,0x30U));
    HAL_Delay(10U);
    TRY("WIA",transfer(m,MAG_WIA,1U,&m->wia));
    if (m->wia!=MAG_EXPECTED_ID) return HAL_ERROR;
    TRY("mag reset",mag_write(m,MAG_CNTL2,1U));
    TRY("power down",mag_write(m,MAG_CNTL1,0U));
    TRY("fuse ROM mode",mag_write(m,MAG_CNTL1,0x0FU));
    for (uint8_t i=0;i<3U;i++) {
        TRY("ASA",transfer(m,(uint8_t)(MAG_ASAX+i),1U,&m->asa[i]));
        if(m->asa[i]==0U || m->asa[i]==255U) return HAL_ERROR;
        m->adjustment[i]=1.0f+((float)m->asa[i]-128.0f)/256.0f;
    }
    TRY("exit fuse ROM",mag_write(m,MAG_CNTL1,0U));
    TRY("continuous 16-bit 100Hz",mag_write(m,MAG_CNTL1,0x16U));
    TRY("mode readback",transfer(m,MAG_CNTL1,1U,&mode));
    if ((mode&0x1FU)!=0x16U) return HAL_ERROR;
    /* Stream ST1,HXL,HXH,HYL,HYH,HZL,HZH,ST2 into EXT_SENS_DATA. */
    TRY("shadow delay",write_verify(d,MST_DELAY_CTRL,0x80U,0x9FU));
    TRY("SLV0 address",write_verify(d,SLV0_ADDR,0x80U|MAG_ADDR,0xFFU));
    TRY("SLV0 start register",write_verify(d,SLV0_REG,MAG_ST1,0xFFU));
    TRY("wait external data",write_verify(d,MST_CTRL,MST_WAIT_FOR_ES|MST_CLK_400KHZ,0x4FU));
    TRY("SLV0 stream",write_verify(d,SLV0_CTRL,0x88U,0xFFU));
    HAL_Delay(30U);
    TRY("stream bus status",MPU9250_ReadRegister(d,MST_STATUS,&m->last_mst_status));
    if(m->last_mst_status&0x21U) return HAL_ERROR;
    m->ready=1U; m->init_stage="OK";
    return HAL_OK;
#undef TRY
}

static int16_t le16(const uint8_t *b)
{
    return (int16_t)((uint16_t)b[0]|((uint16_t)b[1]<<8));
}

AK8963_Result AK8963_Read(AK8963_Handle_t *m,AK8963_Sample_t *out)
{
    if (!m || !m->ready || !m->imu || !out) return AK8963_BUS_ERROR;
    MPU9250_Handle_t *d=m->imu;
    if (MPU9250_ReadRegister(d,MST_STATUS,&m->last_mst_status)!=HAL_OK ||
        (m->last_mst_status&0x21U)) return AK8963_BUS_ERROR;
    uint8_t tx[9]={EXT_SENS_DATA_00|0x80U},rx[9]={0};
    HAL_GPIO_WritePin(d->cs_port,d->cs_pin,GPIO_PIN_RESET);
    HAL_StatusTypeDef s=HAL_SPI_TransmitReceive(d->hspi,tx,rx,9U,MPU9250_SPI_TIMEOUT_MS);
    HAL_GPIO_WritePin(d->cs_port,d->cs_pin,GPIO_PIN_SET);
    if(s!=HAL_OK) return AK8963_BUS_ERROR;
    if(!(rx[1]&0x01U)) return AK8963_NOT_READY;
    if(rx[8]&0x08U) return AK8963_OVERFLOW;
    if(!(rx[8]&0x10U)) return AK8963_BAD_MODE;
    AK8963_Sample_t v={0};
    v.st1=rx[1]; v.st2=rx[8];
    for(unsigned i=0;i<3;i++) {
        v.raw[i]=le16(&rx[2+2*i]);
        v.native_ut[i]=(float)v.raw[i]*0.15f*m->adjustment[i];
    }
    /* AK8963 axes relative to MPU9250 accelerometer/gyro axes. */
    v.imu_ut[0]=v.native_ut[1];
    v.imu_ut[1]=v.native_ut[0];
    v.imu_ut[2]=-v.native_ut[2];
    *out=v;
    return AK8963_OK;
}

