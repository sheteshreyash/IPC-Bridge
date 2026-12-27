"""Passive Jetson samples on the checker's host monotonic clock."""
import csv
import time
import sys
from pathlib import Path

sync = Path('/sys/bus/spi/devices/spi0.1/statistics/spi_sync')


def irq():
    rows = [
        r
        for r in Path('/proc/interrupts').read_text().splitlines()
        if 'telem0' in r
    ]
    if len(rows) != 1:
        raise ValueError('Expected a single telem0 IRQ')
    total = 0
    for x in rows[0].split()[1:]:
        if not x.isdigit():
            break
        total += int(x)
    return total


if __name__ == '__main__':
    with open(sys.argv[1], 'x') as out:
        w = csv.writer(out)
        w.writerow(['begin_ns', 'end_ns', 'irq', 'sync'])
        while True:
            start = int(time.monotonic()*1e9)
            a = irq()
            calls = int(sync.read_text())
            b = irq()
            end = int(time.monotonic()*1e9)
            if a == b and end-start < 2000000:
                w.writerow([start, end, a, calls])
                out.flush()
            time.sleep(1.013)
