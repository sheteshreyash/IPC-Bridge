#ifndef S5_IPC_H
#define S5_IPC_H
#include <stddef.h>
#include <stdint.h>
int S5_IpcInit(void);
void S5_IpcPublish(uint32_t source, uint32_t ms, const float a[3], const float g[3], int clipped);
void S5_IpcTask(void *argument);
int S5_IpcReport(char *buf, size_t size);
extern volatile uint32_t sprint5_ipc_stack_words;
#endif
