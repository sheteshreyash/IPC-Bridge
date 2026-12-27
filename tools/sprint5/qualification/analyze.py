"""Offline comparison of a single boot against one uninterrupted reader window.
"""
import csv
import bisect
from collections import Counter
import math
import re
import sys
from pathlib import Path

RUNS = {'smoke': (3000, 25), 't09': (64000, 600),
        'hour': (380000, 3600), 'wrap': (460000, 4321)}
MASK = 0xffffffff


def require(ok, why):
    if not ok:
        raise ValueError(why)


def snapshots(lines):
    pending = None
    for line in lines:
        if line.startswith('S5_IPC REAL '):
            pending = dict((k, int(v)) for k, v in re.findall(
                r'([A-Z_]+):(\d+)(?= |$)', line))
        elif line.startswith('S5_TX ') and pending is not None:
            m = re.fullmatch(
                r'S5_TX OK:1 SEQ:(\d+) SRC:(\d+) US:(\d+) '
                r'MG:(-?\d+),(-?\d+),(-?\d+) '
                r'MDPS:(-?\d+),(-?\d+),(-?\d+)', line)
            if m:
                seq, source, ts, *axes = map(int, m.groups())
                yield seq, ts, axes, source, pending
            pending = None
        else:
            pending = None


def analyze(root):
    j = root/'jetson'
    mode = (j/'mode').read_text().strip()
    count, seconds = RUNS[mode]
    require((j/'exit-code').read_text().strip() == '0' and
            'PASS {} consecutive frames (stream)'.format(count) in
            (j/'check.txt').read_text(), 'Jetson checker did not pass')
    lines = (root/'uart.log').read_text(errors='replace').splitlines()
    require(sum('=== SPRINT 5 ' in s for s in lines) == 1 and
            any('SPRINT 5 M6 PROFILE' in s for s in lines), 'Need one M6 boot')
    snaps = list(snapshots(lines))
    require(all(b[0] >= a[0] for a, b in zip(snaps, snaps[1:])),
            'UART sequence moved backwards')
    wanted = {s[0]: s for s in snaps}
    matched = []
    times = []
    jit = []
    span = wraps = n = 0
    last = 0
    with (j/'stream.csv').open() as f:
        rows = csv.reader(f)
        header = ('host_ns seq ts_us ax_mg ay_mg az_mg gx_mdps gy_mdps '
                  'gz_mdps').split()
        require(next(rows, []) == header, 'CSV header')
        for n, row in enumerate(rows, 1):
            host, seq, ts, *axes = map(int, row)
            require(len(axes) == 6 and 0 <= ts <= MASK, 'Bad row')
            if n == 1:
                start = host
                first_seq = seq
                prev = seq
                oldhost = host
            else:
                dt = (ts-last) & MASK
                require(seq == prev+1 and 0 < dt <= 20000
                        and dt % 1000 == 0 and host >= oldhost,
                        'Sequence or timestamp at row %s' % n)
                wraps += ts < last
                jit.append(abs(dt-10000))
                span += dt
            times.append(host)
            if seq in wanted:
                point = wanted[seq]
                require((ts, axes) == point[1:3], 'UART mismatch at %d' % seq)
                matched.append((point, span, host))
            prev, last, oldhost = seq, ts, host
    require(n == count and
            min(span/1e6, (host-start)/1e9) >= seconds,
            'Short capture')
    require(mode != 'wrap' or wraps, 'No observed rollover')
    hz = (n-1)*1e6/span
    p99 = sorted(jit)[math.ceil(.99*len(jit))-1]
    print(
        'Rows %d, %.3f Hz, %.3f MCU seconds, wraps %d, '
        'p99/max jitter %d/%d us' %
        (n, hz, span/1e6, wraps, p99, max(jit)))
    require(95 <= hz <= 105 and p99 <= 2000,
            'Timing outside checker bounds')
    require(len(matched) >= 2, 'Need two distinct shared TX records')
    a, t0, h0 = matched[0]
    b, t1, h1 = matched[-1]
    duration = min((t1-t0)/1e6, (h1-h0)/1e9)
    print('Matched %d distinct UART packets. Aligned interval '
          '(%d, %d] %.3f s' %
          (len(matched), a[0], b[0], duration))
    require(duration >= (10 if mode == 'smoke' else 600),
            'Insufficient aligned coverage')
    for point, _, _ in matched:
        seq, _, _, _, stat = point
        require(stat['ARM']-stat['BUSY'] == seq+1 and stat['BUSY'] in (0, 1),
                'Unresolved in-flight transfer at seq %d' % seq)
        require(stat["DONE"]-a[4]["DONE"] == seq-a[0], "DONE mismatch")
        require(stat["SKIP"] == a[4]["SKIP"], "Source skips")
        for key in ('TO', 'ERR', 'RST', 'NSS_LOW', 'STALE', 'REJ'):
            require(stat[key] == a[4][key],
                    key+' changed inside nominal interval')
    armed = (b[4]['ARM']-b[4]['BUSY'])-(a[4]['ARM']-a[4]['BUSY'])
    done = b[4]['DONE']-a[4]['DONE']
    received = b[0]-a[0]
    print('Resolved arms %d, DONE delta %d, reader %d, SKIP delta %d' %
          (armed, done, received, b[4]['SKIP']-a[4]['SKIP']))
    require(armed == done == received and b[3]-a[3] == received and
            b[4]['SKIP'] == a[4]['SKIP'], 'Unreconciled counts or source gaps')
    for name in ('irq', 'sync'):
        before = int((j/('before.'+name)).read_text())
        after = int((j/('after.'+name)).read_text())
        delta = after-before
        print('Outer %s delta %d (includes warmup and process overhead)' %
              (name, delta))
        require(delta > 0, 'Counter inactive')
    # Use only samples between reader packets and away from either edge.
    # A matching delta is corroboration. Latency or backlog can shift
    # boundaries.
    points = []
    with (j/'counters.csv').open() as f:
        for row in csv.DictReader(f):
            begin, end, irq, sync = map(
                int, (row[k] for k in ('begin_ns', 'end_ns', 'irq', 'sync')))
            i = bisect.bisect_right(times, begin)
            if (0 < i < len(times) and h0 <= begin <= end <= h1
                    and begin-times[i-1] >= 1500000 and times[i]-end >= 1500000
                    and times[i]-times[i-1] < 15000000):
                points.append((first_seq+i-1, irq, sync, begin))
    require(len(points) >= 2, 'Insufficient stable kernel samples')
    x, y = points[0], points[-1]
    kernel_span = (y[3]-x[3])/1e9
    print('Kernel samples %d, %.3f s, reader/IRQ/spi_sync deltas %d/%d/%d' %
          (len(points), kernel_span, y[0]-x[0], y[1]-x[1], y[2]-x[2]))
    offsets = Counter((irq-seq, calls-seq) for seq, irq, calls, _ in points)
    print('Distinct counter offsets:', len(offsets))
    require(kernel_span >= (5 if mode == 'smoke' else 600),
            'Insufficient stable counter coverage')
    require(y[0]-x[0] == y[1]-x[1] == y[2]-x[2],
            'Endpoint deltas differ. Inspect counters for backlog or missed '
            'IRQs')
    if len(offsets) > 1:
        print('REVIEW intermediate offsets before accepting T09')
    active = 0
    epoch = None
    with (root/'attitude.csv').open() as f:
        for r in csv.DictReader(f):
            if not a[3] <= int(r['seq']) <= b[3]:
                continue
            if epoch is None:
                epoch = r['epoch']
            require(
                r['epoch'] == epoch
                and r['mahony_valid'] == r['eskf_valid'] == '1'
                and int(r['gap']) == int(r['eskf_errors']) == 0,
                'Attitude fault inside window')
            active += 1
    require(active >= duration/2, 'Sparse attitude evidence')
    print(
        'PASS aligned stream and sampled attitude checks only. Review kernel '
        'counters, logs, build and profile separately.')


if __name__ == '__main__':
    try:
        analyze(Path(sys.argv[1]))
    except (ValueError, KeyError, OSError, IndexError) as exc:
        sys.exit('INCOMPLETE or FAIL: '+str(exc))
