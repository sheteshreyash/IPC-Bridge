# IPC Bridge

Real-time IMU telemetry from STM32H753ZI to Linux on a Jetson Nano

A NUCLEO-H753ZI reads a nine-axis IMU, estimates relative orientation and sends six motion channels to Linux at about 100 Hz. A Jetson application reads one 36-byte packet at a time from `/dev/telem0`. A laptop records the two attitude estimates and system diagnostics independently over USB.

[Final report](docs/sprint_notes/sprint6/sprint6.md) · [Hardware setup](docs/sprint_notes/sprint5/hardware_setup.md) · [Packet layout](docs/sprint_notes/sprint5/ipc_contract.md) · [Diagrams](docs/sprint_notes/sprint5/diagrams.md) · [Reproduce the checks](docs/sprint_notes/sprint6/reproduce.md)

## Sprint 7 · 3D IMU orientation viewer

[Open the Sprint 7 guide](docs/sprint_notes/sprint7/sprint7.md) · [Web dashboard](IPC-Bridge-Web/) · [10-second synthetic demo](IPC-Bridge-3D-demo.mp4)

View the estimated orientation of a GY-92 board, an XYZ cube or a [rigid mounting plate](docs/sprint_notes/sprint7/sprint7.md#check-a-rigid-mount) in a browser. The Jetson runs the project's six-axis observer on the existing SPI measurements. The gravity view preserves startup tilt, even with the sensor hanging upside down. Relative rotation uses a saved zero. Yaw is local and can drift. Try the synthetic demo by opening `IPC-Bridge-Web/dashboard/index.html` locally. Live Jetson validation is pending.

![Synthetic 3D IMU visualization](docs/sprint_notes/sprint7/preview.png)

## How a sample reaches Linux

```mermaid
flowchart TD
    I["MPU9250 with AK8963"] -->|SPI3| S["STM32 sensor task"]
    S -->|Ordered queue| A["Mahony and error-state Kalman filter"]
    S -->|Latest sample| P["SPI1 slave"]
    A -->|USART3 via ST-LINK| L["Laptop · relative angles and diagnostics"]
    P -->|DATA_READY| J["Jetson · IRQ and SPI worker"]
    J -->|CS1 and clock| P
    P -->|36 bytes on MISO| J
    J -->|Valid magic and FIFO space| U["Linux reader · /dev/telem0"]
    U --> O["Jetson · six-axis observer"]
    O -->|Server-sent events| V["Browser · 3D board and telemetry"]
```

Fusion needs the samples in order. Telemetry favors a fresh sample when the host is ready. That difference matters when diagnosing loss. The STM32 can complete a transfer even if the Linux FIFO later drops the packet. See the [design decisions](docs/sprint_notes/sprint6/design.md).

## What the bench demonstrated

| Observation | Result |
| --- | --- |
| Two separate Jetson endurance runs | 380,000 and 460,000 consecutive packets at 99.965 Hz, one timestamp rollover each |
| Release stream | 12,000 consecutive packets, all six channels matched in 23 overlapping UART reports |
| Release CPU idle at 64 MHz | 49.90% and 60.35% at the two diagnostic delays |
| Three-second reader pause | 187 missing packets followed by 1,000 consecutive intervals |

A separate capture missed six sequence numbers. Its cause remains open. The suspended IMU had no independent angle reference. This is a bench prototype with no flight qualification. See [measurements and limits](docs/sprint_notes/sprint6/results.md) and the [test matrix](docs/sprint_notes/sprint6/validation.md).

## Try it without hardware

From the repository root on Linux with a C compiler, Python 3 and a POSIX shell, run

```bash
sh tools/sprint5/verify.sh
python3 tools/sprint5/qualification/test_analysis.py
```

These commands generate test fixtures and exercise packet decoding, estimator behavior, wrap handling and analysis checks. For a physical run, start with the [CS1 wiring and driver checks](docs/sprint_notes/sprint5/hardware_setup.md). The original CS0 overlay targets a different chip select.

## Explore the implementation

| Component | Entry point |
| --- | --- |
| STM32 acquisition, RTOS tasks and filters | [Firmware sources](firmware/stm32/cubeide_projects/sprint5-realtime-integration/Core/Src/) |
| Packet definition | [Shared C header](shared/telem0_protocol.h) |
| IRQ, SPI transaction and FIFO | [Linux driver](kernel/telem0_driver.c) |
| 3D viewer, web service and tests | [Sprint 7 dashboard](IPC-Bridge-Web/dashboard/) |
| Stream verification and attitude plot | [Jetson reader](tools/sprint5/check_real.py) · [Laptop plotter](tools/sprint5/attitude.py) |

## Development history

[1 · UART](docs/sprint_notes/sprint1/sprint1.md) → [2 · FreeRTOS](docs/sprint_notes/sprint2/sprint2.md) → [3 · Linux SPI](docs/sprint_notes/sprint3/sprint3.md) → [4 · Bare-metal IMU](docs/sprint_notes/sprint4/sprint4.md) → [5 · Real-time integration](docs/sprint_notes/sprint5/sprint5.md) → [6 · Evaluation](docs/sprint_notes/sprint6/sprint6.md) → [7 · 3D viewer](docs/sprint_notes/sprint7/sprint7.md)

See the [project license](LICENSE). Third-party components retain their respective licenses.
