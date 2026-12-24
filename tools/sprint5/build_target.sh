#!/bin/sh
set -eu
cd "$(dirname "$0")/../../firmware/stm32/cubeide_projects/sprint5-realtime-integration"
rt=Middlewares/Third_Party/FreeRTOS/Source
hal=Drivers/STM32H7xx_HAL_Driver
set -- -std=gnu11 -DUSE_HAL_DRIVER -DSTM32H753xx -ICore/Inc -I"$hal/Inc" \
    -I"$hal/Inc/Legacy" -IDrivers/CMSIS/Device/ST/STM32H7xx/Include \
    -IDrivers/CMSIS/Include -I"$rt/include" -I"$rt/CMSIS_RTOS_V2" \
    -I"$rt/portable/GCC/ARM_CM4F"
mkdir -p build
arm-none-eabi-gcc "$@" -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard \
    -Og -g -ffunction-sections -fdata-sections --specs=nano.specs --specs=nosys.specs \
    Core/Src/*.c Core/Startup/*.s "$hal"/Src/*.c "$rt"/*.c "$rt"/CMSIS_RTOS_V2/cmsis_os2.c \
    "$rt"/portable/GCC/ARM_CM4F/port.c "$rt"/portable/MemMang/heap_4.c \
    -TSTM32H753ZITX_FLASH.ld -Wl,--gc-sections,-Map=build/sprint5.map \
    -Wl,--start-group -lc -lm -Wl,--end-group -o build/sprint5.elf
arm-none-eabi-size build/sprint5.elf
