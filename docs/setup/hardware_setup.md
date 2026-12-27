# Sprint 4 hardware setup

NUCLEO-H753ZI + GY-92/65 breakout (MPU9250/AK8963). Use 3.3 V logic and common ground; verify the breakout supply. The existing suspended mounting is retained for bench development.

| IMU pin | STM32 pin | Function |
| --- | --- | --- |
| VCC | 3.3 V | Supply |
| GND | GND | Ground |
| SCL/SCLK | PC10 | SPI3 clock |
| SDA/SDI | PB2 | SPI3 MOSI |
| AD0/SDO | PC11 | SPI3 MISO |
| NCS | PD14 | Manual chip select, active low |
| FSYNC | GND | Unused sync |
| EDA, ECL, INT | Not connected | Auxiliary I2C is internal; data ready polled |

USART3 through ST-LINK VCP: 115200 8N1. Avoid conductive surfaces and tension on wires. The released project uses a proposed SPI prescaler /128 (625 kHz from 80 MHz); verify against the actual bench build. /256 (312.5 kHz) is the initial proven setting.

SPI1 and PB1 DATA_READY assignments are retained for Sprint 5. Do not connect or expect a running Jetson IPC producer from this standalone build. Existing Sprint 3 wiring is in [release v0.3](../sprint_notes/sprint3/release_v0.3.md).
