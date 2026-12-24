#include "s5_ipc.h"
#include "s5_real.h"
#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include <stdio.h>

extern SPI_HandleTypeDef hspi1;
static TaskHandle_t owner;
static uint8_t tx[S5_BYTES], rx[S5_BYTES];
volatile uint32_t sprint5_ipc_stack_words;
typedef struct {
    uint32_t armed, done, timeout, error, reset, blocked, last_hal, active;
    uint32_t skipped, stale, rejected, last_seq;
    S5Measurement last;
} IpcStats;
static volatile IpcStats stats;

/* One producer, one consumer. IPC cannot consume attitude queue entries. */
static QueueHandle_t latest;
int S5_IpcInit(void)
{
    latest=xQueueCreate(1,sizeof(S5Measurement));
    return latest!=NULL;
}

void S5_IpcPublish(uint32_t source,uint32_t ms,const float a[3],const float g[3],int clipped)
{
    S5Measurement m;
    if (clipped || !S5_Convert(&m,source,ms,a,g)) {
        stats.rejected++;
        return;
    }
    (void)xQueueOverwrite(latest,&m);
}

static void ready(GPIO_PinState level)
{
    HAL_GPIO_WritePin(DATA_READY_GPIO_Port, DATA_READY_Pin, level);
}

/* Only SPI1 uses these IT callbacks. SPI3 stays with SensorTask. */
static void finish(SPI_HandleTypeDef *h, uint32_t event)
{
    if (h != &hspi1 || !stats.active) return;
    BaseType_t wake=pdFALSE;
    ready(GPIO_PIN_RESET);
    stats.active=0;
    xTaskNotifyFromISR(owner,event,eSetBits,&wake);
    portYIELD_FROM_ISR(wake);
}

void HAL_SPI_TxRxCpltCallback(SPI_HandleTypeDef *h) { finish(h,1U); }
void HAL_SPI_ErrorCallback(SPI_HandleTypeDef *h) { finish(h,2U); }

/* IT-only dedicated SPI1. Fence old IRQs and flush partial FIFOs without
 * touching the PLL shared with SPI3. HAL init with READY skips MSP setup. */
static void recover(void)
{
    HAL_NVIC_DisableIRQ(SPI1_IRQn);
    ready(GPIO_PIN_RESET);
    stats.active=0;
    stats.last_hal=hspi1.ErrorCode;
    __HAL_RCC_SPI1_FORCE_RESET();
    __DSB();
    __HAL_RCC_SPI1_RELEASE_RESET();
    __DSB();
    hspi1.State=HAL_SPI_STATE_READY;
    hspi1.Lock=HAL_UNLOCKED;
    hspi1.TxXferCount=0;
    hspi1.RxXferCount=0;
    while (HAL_SPI_Init(&hspi1)!=HAL_OK) {
        stats.error++;
        vTaskDelay(pdMS_TO_TICKS(250));
    }
    HAL_NVIC_ClearPendingIRQ(SPI1_IRQn);
    uint32_t stale;
    (void)xTaskNotifyWait(0,UINT32_MAX,&stale,0);
    stats.reset++;
    HAL_NVIC_EnableIRQ(SPI1_IRQn);
    vTaskDelay(pdMS_TO_TICKS(100));
}

static void transfer(const S5Measurement *m)
{
    uint32_t event=0;
    if (HAL_GPIO_ReadPin(GPIOA,GPIO_PIN_4)!=GPIO_PIN_SET) {
        stats.blocked++;
        return;
    }
    S5_Real(tx,stats.armed,m);
    stats.active=1;
    if (HAL_SPI_TransmitReceive_IT(&hspi1,tx,rx,S5_BYTES)!=HAL_OK) {
        stats.error++;
        recover();
        return;
    }
    stats.armed++;
    /* Allow initial TXP interrupts to fill the FIFO before the host edge. */
    taskENTER_CRITICAL();
    if (stats.active && hspi1.TxXferCount < S5_BYTES &&
        HAL_GPIO_ReadPin(GPIOA,GPIO_PIN_4)==GPIO_PIN_SET) {
        ready(GPIO_PIN_SET);
    } else {
        taskEXIT_CRITICAL();
        stats.error++;
        recover();
        return;
    }
    taskEXIT_CRITICAL();
    if (xTaskNotifyWait(0,UINT32_MAX,&event,pdMS_TO_TICKS(50))!=pdTRUE) {
        stats.timeout++;
    } else if (event==1U && !hspi1.ErrorCode &&
               !hspi1.RxXferCount && !hspi1.TxXferCount) {
        stats.last=*m;
        stats.last_seq=stats.armed-1U;
        stats.done++;
        return;
    } else {
        stats.error++;
    }
    recover();
}

void S5_IpcTask(void *argument)
{
    (void)argument;
    owner=xTaskGetCurrentTaskHandle();
    ready(GPIO_PIN_RESET);
    /* PA4 NSS idle high with Jetson unplugged. Retain SPI1 AF5. */
    MODIFY_REG(GPIOA->PUPDR, 3U<<8, 1U<<8);
    uint32_t prior=0;
    for (;;) {
        S5Measurement m;
        if (xQueueReceive(latest,&m,pdMS_TO_TICKS(100))==pdPASS) {
            /* Sensor sequence starts at 1. Include acquisition gaps and overwrites. */
            stats.skipped+=m.source-prior-1U;
            prior=m.source;
            if ((uint32_t)(HAL_GetTick()-m.ms)>20U) stats.stale++;
            else transfer(&m);
            /* Keep DATA_READY low between transactions, even after a late host. */
            vTaskDelay(pdMS_TO_TICKS(2));
        }
        sprint5_ipc_stack_words=uxTaskGetStackHighWaterMark(NULL);
    }
}

int S5_IpcReport(char *buf, size_t size)
{
    taskENTER_CRITICAL();
    IpcStats s=stats;
    taskEXIT_CRITICAL();
    return snprintf(buf,size,"S5_IPC REAL ARM:%lu DONE:%lu TO:%lu ERR:%lu RST:%lu NSS_LOW:%lu HAL:%08lx BUSY:%lu STACK_W:%lu SKIP:%lu STALE:%lu REJ:%lu\r\nS5_TX OK:%u SEQ:%lu SRC:%lu US:%lu MG:%ld,%ld,%ld MDPS:%ld,%ld,%ld\r\n",
        (unsigned long)s.armed,(unsigned long)s.done,(unsigned long)s.timeout,
        (unsigned long)s.error,(unsigned long)s.reset,(unsigned long)s.blocked,
        (unsigned long)s.last_hal,(unsigned long)s.active,(unsigned long)sprint5_ipc_stack_words,
        (unsigned long)s.skipped,(unsigned long)s.stale,(unsigned long)s.rejected,
        (unsigned)(s.done!=0U),(unsigned long)s.last_seq,(unsigned long)s.last.source,
        (unsigned long)(s.last.ms*1000U),
        (long)s.last.mg[0],(long)s.last.mg[1],(long)s.last.mg[2],
        (long)s.last.mdps[0],(long)s.last.mdps[1],(long)s.last.mdps[2]);
}
