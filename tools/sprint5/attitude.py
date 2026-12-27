"""Decode Sprint-5 attitude v1 records from a raw log or live serial device."""

import argparse
import csv
import math
import subprocess
import sys
import time
from collections import deque
from contextlib import ExitStack
from pathlib import Path

FIELDS = ('frame seq ms epoch mahony_valid eskf_valid '
          'mr_md mp_md my_md er_md ep_md ey_md '
          'bx_mdps by_mdps bz_mdps mag_valid mx_nt my_nt mz_nt '
          'acc_used mag_used acc_reject mag_reject eskf_errors').split()


def decode(line):
    if not line.startswith(b'S5_ATT,'):
        return
    parts = (line.strip().replace(b'<\\r>', b'')
             .replace(b'<\\n>', b'').split(b','))
    if len(parts) != len(FIELDS)+2 or parts[1] != b'1':
        raise ValueError('Malformed or unsupported S5_ATT record')
    row = list(map(int, parts[2:]))
    if any(row[i] not in (0, 1) for i in (4, 5, 15, 19, 20)):
        raise ValueError('Invalid flag')
    return row


def chart(png=None):
    import matplotlib
    matplotlib.use("Agg" if png else "TkAgg", force=True)
    import matplotlib.pyplot as plt
    fig, axes = plt.subplots(3, 1, sharex=True, figsize=(11, 7))
    for ax, name in zip(axes, ['Roll', 'Pitch', 'Yaw']):
        ax.set_ylabel(name+' (°)')
        ax.grid(alpha=.25)
        ax.plot([], [], label='Mahony', color='#146d85')
        ax.plot([], [], '--', label='ESKF', color='#db6923')
    axes[0].legend(ncol=2)
    axes[-1].set_xlabel('MCU elapsed seconds')
    fig.suptitle('Relative attitude · gaps mark missing or invalid data')
    fig.tight_layout(rect=(0, 0, 1, .96))

    def draw(points, live):
        for i, ax in enumerate(axes):
            for j, line in enumerate(ax.lines):
                line.set_data([p[0] for p in points],
                              [p[1+i+3*j] for p in points])
            ax.relim()
            ax.autoscale_view()
        if png:
            with open(png, 'xb') as image:
                fig.savefig(image, format='png', dpi=155)
            plt.close(fig)
        elif live:
            plt.pause(.01)
        else:
            plt.show()
        return plt.fignum_exists(fig.number)
    return draw


def append_points(points, elapsed, gap, row):
    if gap:
        points.append([elapsed/1000]+[math.nan]*6)
    points.append([elapsed/1000]+[
        row[i+6]/1000 if row[4+i//3] else math.nan for i in range(6)])


def follow(path):
    # This process owns only the GUI. The parent owns UART and both files.
    draw = chart()
    points = deque(maxlen=300)
    with open(path, newline='') as stream:
        stream.readline()
        while True:
            while True:
                pos = stream.tell()
                line = stream.readline()
                if not line.endswith('\n'):
                    stream.seek(pos)
                    break
                elapsed, gap, *row = map(int, line.strip().split(','))
                append_points(points, elapsed, gap, row)
            if not draw(points, True):
                return
            time.sleep(.08)


def stop_plot(proc):
    if proc.poll() is None:
        proc.terminate()
        proc.wait()


def main():
    parser = argparse.ArgumentParser()
    src = parser.add_mutually_exclusive_group(required=True)
    src.add_argument('--port')
    src.add_argument('--log')
    parser.add_argument('--csv', required=True)
    parser.add_argument('--raw',
                        help=('save all UART lines for health and SPI '
                              'checks'))
    parser.add_argument('--wait-boot', action='store_true',
                        help=('discard input until the next Sprint 5 boot '
                              'banner'))
    parser.add_argument('--plot', action='store_true')
    parser.add_argument('--png', help='save replay graph without a display')
    args = parser.parse_args()
    if args.png and (args.port or args.plot):
        parser.error('--png works with --log and without --plot')
    paths = [
        Path(p).expanduser().resolve()
        for p in (args.csv, args.raw, args.png) if p
    ]
    if len(paths) != len(set(paths)):
        parser.error('Output paths must be distinct')
    for path in paths:
        if path.exists():
            parser.error(
                'Already exists. Choose a new output name for ' + str(path)
            )
    proc = None
    draw = chart(args.png) if args.log and (args.plot or args.png) else None
    points = deque(maxlen=300 if args.port else None)
    waiting = args.wait_boot
    limit_ms = 500
    prev = None
    count = elapsed = gaps = paired = 0
    with ExitStack() as stack:
        if args.port:
            import serial  # type: ignore[import-untyped]
            stream = stack.enter_context(
                serial.Serial(args.port, 115200, timeout=2)
            )
        else:
            stream = stack.enter_context(open(args.log, 'rb'))
        out = stack.enter_context(open(args.csv, 'x', newline=''))
        raw = stack.enter_context(open(args.raw, "xb")) if args.raw else None
        writer = csv.writer(out)
        writer.writerow(['elapsed_ms', 'gap'] + FIELDS)
        out.flush()
        if args.port and args.plot:
            proc = subprocess.Popen([
                sys.executable, '-s', str(Path(__file__).resolve()),
                '--follow-csv', args.csv,
            ])
            stack.callback(stop_plot, proc)
            print('Recording. Press Ctrl+C here to stop, even if the plot '
                  'closes.',
                  flush=True)
        malformed = 0
        try:
            if waiting:
                print('Waiting for Sprint 5 boot banner. '
                      'Press Nucleo RESET once.', flush=True)
            while True:
                line = stream.readline()
                if not line:
                    if waiting and args.port:
                        continue
                    if args.port:
                        raise SystemExit('UART timeout')
                    if waiting:
                        raise SystemExit('No Sprint 5 boot banner')
                    break
                banner = b'=== SPRINT 5 ' in line
                if waiting:
                    if not banner:
                        continue
                    waiting = False
                    print('Boot detected. Recording.', flush=True)
                elif banner and prev is not None:
                    raise SystemExit('New boot detected. Start a new capture.')
                # The M6 diagnostic build switches delays mid-run. Allow
                # the transition before the first slow PERF report arrives.
                if (b'SPRINT 5 M6 PROFILE' in line or
                        (line.startswith(b'S5_PERF ') and
                         b'DELAY_MS:' in line)):
                    limit_ms = 1500
                if raw:
                    raw.write(line)
                    if args.port:
                        raw.flush()
                if proc is not None and proc.poll() is not None:
                    print('Plot closed. Recording continues until Ctrl+C.',
                          flush=True)
                    proc = None
                try:
                    row = decode(line)
                except ValueError:
                    malformed += 1
                    print('Skipped malformed attitude record', file=sys.stderr)
                    continue
                if row is None:
                    continue
                gap = False
                if prev:
                    dt = (row[2]-prev[2]) & 0xffffffff
                    if dt > 0x7fffffff:
                        raise SystemExit('Clock reset. Start a new capture.')
                    elapsed += dt
                    gap = (row[0] != (prev[0]+1) % 2**32 or
                           row[3] != prev[3] or dt > limit_ms or not dt)
                gaps += gap
                writer.writerow([elapsed, int(gap)] + row)
                if args.port:
                    out.flush()
                prev = row
                count += 1
                paired += row[4] and row[5]
                if draw:
                    append_points(points, elapsed, gap, row)
        except KeyboardInterrupt:
            pass
        if malformed:
            print('Malformed records:',
                  malformed)
        if not paired:
            raise SystemExit('No valid paired S5_ATT v1 samples')
        print('%d records, %d valid pairs, %d discontinuities' %
              (count, paired, gaps))
        if draw and args.log:
            draw(points, False)


if __name__ == '__main__':
    if len(sys.argv) == 3 and sys.argv[1] == '--follow-csv':
        follow(sys.argv[2])
    else:
        main()
