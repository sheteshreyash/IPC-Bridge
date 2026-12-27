"""Sprint 5 T11 slow reader. Python 3.6+. Run as sole /dev/telem0 reader."""
import csv
import os
import select
import struct
import sys
import time

PACKET = struct.Struct('<III6i')
MASK = 0xffffffff


def run(fd, out, pause=3.0, sleep=time.sleep):
    writer = csv.writer(out)
    header = (
        'phase host_ns seq ts_us ax_mg ay_mg az_mg '
        'gx_mdps gy_mdps gz_mdps'
    )
    writer.writerow(header.split())

    def read(phase):
        if not select.select([fd], [], [], 3)[0]:
            raise SystemExit('Timeout in ' + phase)
        data = os.read(fd, PACKET.size)
        if len(data) != PACKET.size:
            raise SystemExit('Short packet')
        magic, seq, ts, *axes = PACKET.unpack(data)
        if magic != 0x54454c4d:
            raise SystemExit('Invalid magic')
        writer.writerow([phase, int(time.monotonic()*1e9), seq, ts] + axes)
        return seq, ts
    for _ in range(128):
        prev, stamp = read('warmup')
    for _ in range(200):
        seq, ts = read('baseline')
        if (seq - prev) & MASK != 1:
            raise SystemExit(
                'Baseline gap. Check competing readers and nominal link.'
            )
        prev, stamp = seq, ts
    out.flush()
    print(
        'Pausing reader for %.1f seconds at seq %d' % (pause, prev),
        flush=True,
    )
    sleep(pause)
    gaps = []
    streak = 0
    for i in range(1500):
        seq, ts = read('resume')
        step = (seq-prev) & MASK
        dt = (ts-stamp) & MASK
        if not 0 < step < 2**31 or not 0 < dt < 2**31:
            raise SystemExit('Duplicate, backwards sequence or bad timestamp')
        if step != 1:
            print('Gap %d -> %d, missing %d' % (prev, seq, step-1))
            gaps.append(step-1)
            streak = 0
        else:
            streak += 1
        prev, stamp = seq, ts
        if gaps and streak >= 1000:
            print(
                'Recovered 1000 consecutive intervals. Missing frames:',
                sum(gaps),
            )
            if len(gaps) > 1:
                raise SystemExit(
                    'Multiple gaps. Review logs before acceptance.'
                )
            return
    raise SystemExit(
        'Pressure or sustained recovery unconfirmed. Review evidence.'
    )


if __name__ == '__main__':
    if len(sys.argv) != 2:
        raise SystemExit('Usage: python3 t11_reader.py NEW.csv')
    with open(sys.argv[1], 'x', newline='') as out:
        fd = os.open('/dev/telem0', os.O_RDONLY | os.O_NONBLOCK)
        try:
            run(fd, out)
        finally:
            os.close(fd)
