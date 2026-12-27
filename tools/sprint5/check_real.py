"""M3 legacy IMU stream checker. Python 3.6+, standard library."""
import argparse
import csv
import os
import re
import select
import struct
import time
import math
from contextlib import ExitStack

F = struct.Struct('<III6i')
MASK = 0xffffffff
HEADER = 'host_ns seq ts_us ax_mg ay_mg az_mg gx_mdps gy_mdps gz_mdps'.split()


def check_uart(csv_path, uart):
    with open(uart, errors='replace') as stream:
        lines = stream.read().replace(chr(0), '')
    pattern = (r'S5_TX OK:1 SEQ:(\d+) SRC:\d+ US:(\d+) '
               r'MG:(-?\d+),(-?\d+),(-?\d+) MDPS:(-?\d+),(-?\d+),(-?\d+)')
    wanted = {}
    for match in re.findall(pattern, lines):
        row = tuple(map(int, match))
        wanted[row[:2]] = row[2:]
    matches = 0
    with open(csv_path, newline='') as stream:
        rows = csv.reader(stream)
        if next(rows, []) != HEADER:
            raise SystemExit('Unexpected CSV header')
        for fields in rows:
            row = tuple(map(int, fields[1:]))
            if row[:2] in wanted:
                if wanted[row[:2]] != row[2:]:
                    raise SystemExit('UART mismatch at seq=%d' % row[0])
                matches += 1
    if not matches:
        raise SystemExit(
            'No matching S5_TX records. Use the same boot and time window.')
    print('PASS %d overlapping UART packets matched all six axes' % matches)


def run():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('path', nargs='?', default='/dev/telem0')
    p.add_argument('--count', type=int, default=1000)
    p.add_argument('--warmup', type=int, default=0)
    p.add_argument('--csv', help='new capture file, refuses overwrite')
    p.add_argument(
        '--uart', help='compare existing --csv against HTerm log and exit'
    )
    p.add_argument(
        '--test', choices=['stream', 'still', 'move'], default='stream'
    )
    p.add_argument('--min-seconds', type=int, default=0)
    p.add_argument('--require-wrap', action='store_true')
    args = p.parse_args()
    live_incompatible = args.uart and (
        args.min_seconds or args.require_wrap
    )
    if args.min_seconds < 0 or live_incompatible:
        p.error(
            'duration and wrap options require live capture and '
            'nonnegative time'
        )
    if args.uart:
        if not args.csv:
            p.error('provide --csv with --uart')
        return check_uart(args.csv, args.uart)
    if args.count < 2 or args.warmup < 0:
        p.error('count >= 2 and warmup >= 0 required')
    with ExitStack() as stack:
        fd = os.open(args.path, os.O_RDONLY | os.O_NONBLOCK)
        stack.callback(os.close, fd)
        writer = None
        if args.csv:
            writer = csv.writer(
                stack.enter_context(open(args.csv, 'x', newline=''))
            )
            writer.writerow(HEADER)
        wraps = 0
        prev = None
        jitter = []
        peak = norm_sum = elapsed = 0
        for i in range(-args.warmup, args.count):
            if not select.select([fd], [], [], 3)[0]:
                raise SystemExit(
                    'Timeout at index %d. Check STATE:3, NSS and IRQ.' % i)
            raw = os.read(fd, F.size)
            now = time.monotonic()
            if len(raw) != F.size:
                raise SystemExit('Short read / EOF at index %d' % i)
            if i < 0:
                continue
            magic, seq, ts, *axes = F.unpack(raw)
            if writer:
                writer.writerow([int(now * 1e9), seq, ts] + axes)
            dummy = [((seq*k) & MASK) % 2000-1000 for k in (7, 11, 13)]
            dummy += [((seq*k) & MASK) % 500-250 for k in (3, 5, 9)]
            if (magic != 0x54454c4d or
                    (axes == dummy and ts == (seq*10000 & MASK))):
                raise SystemExit('Bad magic or M2 dummy frame at %d' % i)
            norm = math.sqrt(sum(x*x for x in axes[:3]))
            gyro = max(map(abs, axes[3:]))
            if max(map(abs, axes[:3])) > 2000 or gyro > 550000:
                raise SystemExit('Axis outside configured limits at %d' % i)
            norm_sum += norm
            peak = max(peak, gyro)
            if prev is None:
                first, start = seq, now
                prev_ts = ts
                print('Excluded %d frames. First seq=%d mg=%s mdps=%s' %
                      (args.warmup, seq, axes[:3], axes[3:]), flush=True)
            else:
                if seq != ((prev + 1) & MASK):
                    raise SystemExit(
                        'Sequence gap %d -> %d at %d' % (prev, seq, i))
                dt = (ts - prev_ts) & MASK
                if not 0 < dt <= 20000 or dt % 1000:
                    raise SystemExit(
                        'Invalid acquisition interval %d us at %d' % (dt, i))
                wraps += ts < prev_ts
                elapsed += dt
                jitter.append(abs(dt - 10000))
            prev, prev_ts = seq, ts
        print('MCU span %.3fs host span %.3fs timestamp wraps %d' %
              (elapsed/1e6, now-start, wraps))
        if min(elapsed/1e6, now-start) < args.min_seconds:
            raise SystemExit('Capture shorter than requested duration')
        if args.require_wrap and not wraps:
            raise SystemExit('No timestamp wrap observed')
        jitter.sort()
        p99 = jitter[math.ceil(.99*len(jitter))-1]
        rate = len(jitter)*1e6/elapsed
        mean = norm_sum/args.count
        print('seq=%d..%d MCU=%.3f Hz read span=%.3fs '
              'p99 jitter=%d us max=%d us '
              'mean |a|=%.1f mg peak gyro=%.3f deg/s' %
              (first, seq, rate, now-start, p99, jitter[-1], mean,
               peak/1000.0))
        if not 95 <= rate <= 105 or p99 > 2000:
            raise SystemExit('Timing outside provisional M3 targets')
        if (args.test == 'still' and
                not (850 <= mean <= 1150 and peak <= 5000)):
            raise SystemExit(
                'Stationary check failed. Check vibration, bias and units.')
        if args.test == 'move' and peak < 10000:
            raise SystemExit('No rotation above 10 deg/s detected')
        print('PASS %d consecutive frames (%s)' % (args.count, args.test))


if __name__ == '__main__':
    run()
