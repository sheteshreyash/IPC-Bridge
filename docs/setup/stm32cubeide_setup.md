# STM32CubeIDE Setup

## Purpose

STM32CubeIDE is used to:

- create the STM32 project
- configure peripherals
- generate code
- flash the Nucleo board
- debug firmware

## Minimum setup

- Install STM32CubeIDE
- Install STM32CubeProgrammer
- Install ST-LINK drivers if needed
- Ensure the Nucleo board is detected

## Sprint 1 peripheral setup

- Board: NUCLEO-H753ZI
- UART: USART3 / VCP
- Baud rate: 115200
- No DMA yet
- No FreeRTOS yet

## Verification

- Create a test project
- Build successfully
- Flash successfully
- See serial data in terminal

## Sprint 4 project

Import `/firmware/stm32/cubeide_projects/sprint4-baremetal-2` via File > Import > General > Existing Projects into Workspace (repository-relative path). Project name is `sprint4-baremetal-2`; do not overwrite Sprint 3. Original CubeMX firmware package: STM32Cube FW_H7 V1.11.2. Clean/build Debug and verify the ELF matches this project. Confirm math library linkage (`-lm`, normally supplied by CubeIDE). Keep host-only tests outside embedded source paths. Flash and capture startup UART plus Live Expressions. See project README for details.
