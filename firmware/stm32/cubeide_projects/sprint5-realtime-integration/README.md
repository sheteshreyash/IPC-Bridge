# Sprint 5 — STM32H753ZI real-time integration

Import this folder as an existing STM32CubeIDE project. Preserve the custom FreeRTOS settings when working with CubeMX. The measured configuration uses **Release** (`-Os`). Check the ELF path before flashing because the supplied launch configuration selects Debug.

The STM32 reads sensors on SPI3, reports attitude over USART3 and transmits six-axis packets over SPI1. Follow the [CS1 wiring guide](../../../../docs/sprint_notes/sprint5/hardware_setup.md) and [M6 test procedure](../../../../docs/sprint_notes/sprint5/m6_implementation.md).

Run `sh tools/sprint5/verify.sh` from the repository root for host tests. These tests do not flash the board.
