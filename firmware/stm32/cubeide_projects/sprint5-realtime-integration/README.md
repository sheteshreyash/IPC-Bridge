# Sprint 5 M1 — RTOS sensor foundation

Independent project derived from the exact supplied Sprint 4 source. See [M1 build and acceptance](../../../../docs/sprint5/m1_implementation.md). Import this directory as an existing project. Clean Debug build, flash, and observe USART3 (115200 8N1). Do not regenerate CubeMX configuration before checking custom RTOS settings. SPI1 IPC remains inactive. Host test sources are outside the CubeIDE Core/Drivers/Middlewares source entries.

Host test (from this directory):

```sh
gcc -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -ICore/Inc tests/test_s5_fusion.c Core/Src/s5_attitude.c Core/Src/attitude_estimator.c Core/Src/sensor_calibration.c -lm -o /tmp/test_s5_fusion
/tmp/test_s5_fusion
```
