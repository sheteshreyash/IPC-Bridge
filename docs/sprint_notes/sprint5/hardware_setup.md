# Sprint 5 wiring and bring-up

RC1 uses **physical pin 26 (CS1)** on the Jetson Nano. Pin 24 belongs to the earlier CS0 setup. The two buses below have different masters.

## SPI3 — STM32 master to MPU9250

| IMU breakout pin | NUCLEO-H753ZI |
| --- | --- |
| VCC / GND | 3.3 V (verify module supply) / GND |
| SCL/SCLK | PC10 (SPI3 SCK) |
| SDA/SDI | PB2 (SPI3 MOSI) |
| AD0/SDO | PC11 (SPI3 MISO) |
| NCS | PD14 (GPIO active low) |
| FSYNC | GND in the baseline wiring. Firmware does not use external sync. |
| INT, EDA, ECL | Connected for initial polling/internal aux bus |

RC1 uses SPI3 mode 0 with a nominal 80 MHz peripheral clock divided by 128 (625 kHz). Connect the Nucleo ST-LINK USB port to the laptop for USART3 at 115200 baud, 8N1.

## SPI1 — Jetson master to STM32 slave

| Jetson physical header pin | Signal | STM32 |
| --- | --- | --- |
| 19 | MOSI | PA7 SPI1 MOSI |
| 21 | MISO | PA6 SPI1 MISO |
| 23 | SCLK | PA5 SPI1 SCK |
| 26 | CS1, active low | PA4 SPI1 NSS |
| 31 | DATA_READY input | PB1 output |
| 20 | GND | GND |

Pin numbers refer to the Jetson 40-pin header. PB1 drives Jetson GPIO200. The Jetson supplies the clock. Use mode 0, 8-bit words, MSB first and hardware chip select. The device tree sets a 1 MHz maximum.

Power down both boards before wiring. Use common ground and 3.3 V logic. Keep supply outputs separate. The Jetson had trouble restarting while the Nucleo remained powered. The cause is unresolved. Avoid independently power-cycling either board with the signal wires connected until power-off isolation has been verified.

## Check the Jetson configuration

The tested Jetson ran Ubuntu 18.04.6 and kernel `4.9.337-tegra`. Its `Telem0CS1` boot entry selected `/boot/telem0-cs1.dtb`. That board-specific file is external to RC1. The [bundled overlay](../../../kernel/dts/jetson/telem0_jetson_overlay.dts) still targets CS0. It cannot reproduce this wiring unchanged.

On the tested image, the controller is `/spi@7000d400`. Its existing `spi@0` child is disabled. The existing `spi@1` child uses `reg = <1>`, compatible `ipc-bridge,telem0`, status `okay`, maximum frequency 1,000,000 Hz and active-high `ready-gpios = <&gpio 200 0>`. It retains hardware CS and the original RX clock tap delay. Preserve a working boot entry. Confirm carrier and image compatibility before deploying a device tree.

Run on the **Jetson** from the repository root. Check the active child before loading the module. If it still says `tegra-spidev`, resolve the boot configuration first.

```bash
tr '\0' '\n' < /sys/bus/spi/devices/spi0.1/of_node/compatible
```

With the correct binding and matching kernel headers, build and load the module if needed.

```bash
make -C kernel
lsmod | grep -q '^telem0_driver ' || sudo insmod ./kernel/telem0_driver.ko
readlink -e /sys/bus/spi/devices/spi0.1/driver
ls -l /dev/telem0
grep telem /proc/interrupts
```

Expect `/sys/bus/spi/drivers/telem0` and a character device. An interrupt count that rises by about 100 per second after calibration indicates READY activity. Verify delivery with the [M6 reader test](m6_implementation.md). A suspended IMU can demonstrate motion but needs an independent reference for accuracy measurements.
