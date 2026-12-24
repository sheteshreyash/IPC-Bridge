#ifndef S5_IPC_H
#define S5_IPC_H
#include <stddef.h>
#include <stdint.h>
void S5_IpcTask(void *argument);
int S5_IpcReport(char *buf, size_t size);
extern volatile uint32_t sprint5_ipc_stack_words;
#endif
