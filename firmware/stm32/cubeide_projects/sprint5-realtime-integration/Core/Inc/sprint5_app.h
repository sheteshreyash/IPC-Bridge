#ifndef SPRINT5_APP_H
#define SPRINT5_APP_H
#include <stdint.h>
int Sprint5_Init(void);
void Sprint5_SensorTask(void *arg);
void Sprint5_AttitudeTask(void *arg);
void Sprint5_DebugTask(void *arg);
void Sprint5_LedTask(void *arg);
#endif
