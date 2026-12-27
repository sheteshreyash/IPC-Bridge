# Sprint 5 M2 — SPI1 dummy transport

> Historical milestone. For RC1 use [CS1 on physical pin 26](hardware_setup.md) and the [M6 procedure](m6_implementation.md).

Hardware acceptance pending. Use the Sprint 5 project on feature/sprint5-realtime-integration. Keep the Sprint 3 driver, overlay and shared ABI unchanged for this first compatibility test. The underlying M1 checks covered short stationary captures. Dynamic response, fault recovery and full endurance remain open.

## Build and first test

Run `sh tools/sprint5/test_dummy.sh` on Ubuntu with cc and Python 3. The script compares 100,004 frames with Sprint 3 packet.c and feeds 1,000 frames into the same checker used on Jetson. This is a host test only.

Leave Jetson disconnected. Refresh the existing project in CubeIDE, clean, build, verify s5_ipc.c appears in the build, flash and run without stopping at breakpoints. Preserve the hand-edited RTOS configuration and avoid IOC regeneration. Watch USART3 at 115200 8N1. Expect S5_IPC DUMMY after each S5_HEALTH. ARM, TO and RST should increase, DONE stays zero. ERR and NSS_LOW should stay zero. PA4 now has an internal pull-up. After calibration check STATE=3, DT near 10 ms, V=1, ERR/QDROP/GAP=0, stable epoch, sprint5_fault=0. Check IPC STACK_W >=128 out of 512 words after multiple attempts. Heap decreases compared with M1 due to the fifth task.

## Design and diagnostic fields

IpcTask (normal priority, 2048 bytes) owns SPI1 below sensor and attitude tasks. The dedicated static TX and RX arrays keep each transfer independent from IMU data. Use existing SPI1 IRQ priority 5 and 1 kHz kernel tick. Arm full-duplex interrupt mode, check TX preload and NSS, then raise PB1. Completion or error lowers PB1 and wakes the task. The initial target period is 10 ms with at least two RTOS delay ticks between successful transactions when running late. No catch-up bursts. The 50 ms deadline and 100 ms recovery delay are bench defaults. Recovery disables SPI1 IRQ, resets SPI1 hardware, reinitializes the handle without changing PLL configuration, drains pending notifications and retries after backoff. No DMA. Never use this reset path for a DMA implementation.

ARM counts successful HAL arms, DONE counts completed transactions on STM32, TO counts timeouts, ERR counts other transport failures, RST counts completed resets, NSS_LOW counts deferred attempts, HAL records the last recovery error bits, BUSY indicates an outstanding arm. Counters accumulate across the session. Compare deltas during testing. DONE alone cannot prove delivery to Linux.

Use 36 bytes, little endian, magic 4d 4c 45 54, then sequence, synthetic timestamp and six signed dummy values. Sequence starts at zero and advances on arm including subsequent timeout. Timestamp is seq times 10000 modulo 2^32, independent of actual delays. Never use it for latency. No source tag or checksum exists. UART S5 continues reporting physical measurements. SPI carries dummy measurements only.

## Jetson bench

With both boards off, verify the previously used Sprint 3 mapping against your carrier and active pinmux. Jetson physical 19/21/23/24 to PA7/PA6/PA5/PA4 respectively, 31 to PB1 ready, 20 to ground. Use common ground, separate power and 3.3 V logic. Preserve SPI3 sensor wiring. Confirm the actual GPIO mapping independently of the DTS numeric identifier.

Use the working Sprint 3 binding, mode 0, 8 bits, MSB first, active-low hardware CS. The archived DTS sets a 1 MHz ceiling. Prefer 500 kHz for initial diagnostics if configurable. Do not bind spidev simultaneously. On Jetson check:

    uname -r
    ls -l /dev/telem0 /sys/bus/spi/devices/
    grep -i telem /proc/interrupts
    sudo dmesg | grep -iE 'telem|spi' | tail -30

Copy tools/sprint5/check_dummy.py to Jetson. Use one reader only. For a clean run start with a fresh driver FIFO and the reader waiting before enabling the producer. Run:

    sudo python3 check_dummy.py /dev/telem0 --count 1000

If the FIFO already overflowed before the reader started, record this and repeat with a fresh stream. The checker allows any first sequence. It exits on the first timeout, short frame, mismatch or sequence break. Verify rising IRQ count, 1,000 consecutive exact frames, growing DONE, no new TO/ERR/RST or M1 errors. Scope PB1, NSS, clock and MISO for 288 clocks per frame. Record actual rate and both ends' counters. Repeat after delayed master startup with boards wired and powered. Confirm recovery without an MCU reset. A reader pause alone does not stop kernel SPI clocks.

## Limits

The legacy driver queues work on rising edges, uses stack SPI buffers and does not verify actual_length. Check short frames, DMA suitability, FIFO overflow and work coalescing before sustained testing. Avoid driver removal with open files or active IRQs. A timeout may race a delayed host request. The guard delay cannot distinguish arbitrarily stale host work. Test partial transactions and delayed clocks on the bench before closing M2. This package does not change the Linux kernel or certify physical timing.
