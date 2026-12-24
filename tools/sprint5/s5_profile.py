"""Compare consecutive full and reduced UART reporting windows on one boot."""
import re
import sys
from pathlib import Path


def summarize(lines):
    totals = {200: [0, 0, 0], 1000: [0, 0, 0]}
    previous = None
    diag = None
    for line in lines:
        if line.startswith("S5_DIAG "):
            diag = line
        if not line.startswith("S5_PERF "):
            continue
        values = dict(re.findall(r"(\w+):(\d+)", line))
        try:
            hz, cycles, idle, delay, ms = (
                int(values[k])
                for k in ("HZ", "CYC", "IDLE", "DELAY_MS", "RUN_MS")
            )
        except KeyError:
            previous = None
            continue
        if previous and ms < previous[1]:
            raise ValueError("Run time restarted. Use a single boot.")
        last, previous = previous, (delay, ms)
        if not last or delay != last[0] or not last[1] or delay not in totals:
            continue
        elapsed = (ms - last[1]) / 1000
        if not (hz and 0 <= idle <= cycles and cycles and
                abs(cycles / hz - elapsed) < 0.15):
            continue
        row = totals[delay]
        row[0] += cycles / hz
        row[1] += idle / hz
        row[2] += 1
    if diag:
        print(diag)
    short = []
    for delay, (duration, idle, count) in totals.items():
        if duration < 45:
            short.append(str(delay))
        if not duration:
            print(f"{delay} ms delay, no usable windows")
            continue
        print(f"{delay} ms delay, {count} windows, {duration:.1f} s, "
              f"idle {100*idle/duration:.2f}% (target >=30%)")

    if short:
        raise ValueError("Incomplete profile. Need 45 usable seconds per "
                         "delay. Short phase(s) in ms: " + ", ".join(short))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("Usage: python3 tools/sprint5/s5_profile.py UART_LOG")
    try:
        summarize(Path(sys.argv[1]).read_text(errors="replace").splitlines())
    except (ValueError, OSError) as error:
        sys.exit(str(error))
