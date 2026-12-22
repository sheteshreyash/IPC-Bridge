# Hardware and bring-up plan

Status: planned. Preserve the proven wiring. Verify the board revision, exact Jetson carrier, header pinout and pinmux before connecting.

## Sensor bus (Sprint 4 baseline)

| GY-92/65 pin | NUCLEO-H753ZI |
| --- | --- |
| VCC / GND | 3.3 V (verify module supply) / GND |
| SCL/SCLK | PC10 (SPI3 SCK) |
| SDA/SDI | PB2 (SPI3 MOSI) |
| AD0/SDO | PC11 (SPI3 MISO) |
| NCS | PD14 (GPIO active low) |
| FSYNC | GND |
| INT, EDA, ECL | Unconnected for initial polling/internal aux bus |

Start with 64 MHz CPU, 80 MHz SPI123 kernel, SPI3 mode 0 and /128 (625 kHz as in tagged main.c). If the actual bench uses /256, record that and use the known-good setting. USART3 VCP 115200 8N1.

## Jetson transport (proposed reuse of Sprint 3 wiring)

| Jetson physical header pin | Signal | STM32 |
| --- | --- | --- |
| 19 | MOSI | PA7 SPI1 MOSI |
| 21 | MISO | PA6 SPI1 MISO |
| 23 | SCLK | PA5 SPI1 SCK |
| 24 | CS0 | PA4 SPI1 NSS |
| 31 | DATA_READY input | PB1 output |
| 20 | GND | GND |

Use 3.3 V logic, common ground, short wires and separate appropriate power supplies; do not connect both boards' supply outputs together. Power down before wiring. SPI1 slave mode 0, hardware NSS, 8-bit MSB first; Jetson is master. Initial master rate target 500 kHz only if supported by both configurations; verify actual controller clock with DSO. Do not assume Linux bus numbering remains the same across carrier/image configurations.

## Bring-up sequence

1. Record Nucleo board label, CubeIDE/toolchain version, clock configuration and exact firmware hash. Reproduce Sprint 4 UART output before changes.
2. On Jetson record `uname -a`, `cat /etc/nv_tegra_release`, `ls /dev/spidev*`, `ls /sys/bus/spi/devices`, `cat /proc/interrupts`. Missing paths may be normal until pinmux/driver is set.
3. Check actual overlay and driver binding; never have spidev and telem0 bound to the same SPI device at the same time. Use matching kernel headers and module vermagic; no blind overlay installation.
4. With sensor pipeline running, test dummy IPC separately using logic analyzer/DSO on ready, NSS, SCLK and MISO. Then enable real packet source.
5. For calibration and quantitative dynamic tests, use a rigid nonmagnetic mount/fixture when available. Suspended IMU is acceptable for functional development only; do not treat it as calibrated.

References: [Sprint 4 hardware](../setup/hardware_setup.md), [Sprint 3 release](../sprint_notes/release_v0.3.md). Sprint 3 documentation has inconsistent MCU naming; Sprint 5 target is H753ZI, verify pin compatibility and exact carrier before use.
