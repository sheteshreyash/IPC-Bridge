"""Verify a fresh run of Sprint 3 dummy frames.
Works on Jetson or with a raw binary capture.
"""
import argparse
import os
import select
import struct
import time

MASK = 0xffffffff
FRAME = struct.Struct("<III6i")


def expected(n):
    acc = [((n*k) & MASK) % 2000-1000 for k in (7, 11, 13)]
    gyro = [((n*k) & MASK) % 500-250 for k in (3, 5, 9)]
    return (0x54454c4d, n, (n*10000) & MASK, *acc, *gyro)


def run():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("path", nargs="?", default="/dev/telem0")
    p.add_argument("--count", type=int, default=1000)
    p.add_argument("--warmup", type=int, default=0,
                   help="discard this many initial complete frames before "
                        "strict validation")
    args = p.parse_args()
    if args.warmup < 0:
        p.error("warmup must be nonnegative")
    if args.count < 1:
        p.error("count must be positive")
    fd = os.open(args.path, os.O_RDONLY | os.O_NONBLOCK)
    prev = None
    first = None
    try:
        # Keep the same reader open so no shell delay can refill the queue.
        for i in range(args.warmup):
            if not select.select([fd], [], [], 3)[0]:
                raise SystemExit("Warmup timeout after %d frames" % i)
            if len(os.read(fd, FRAME.size)) != FRAME.size:
                raise SystemExit("Short read or EOF during warmup at %d" % i)
        if args.warmup:
            print("Excluded %d warmup frames. Starting strict check." %
                  args.warmup, flush=True)
        for i in range(args.count):
            if not select.select([fd], [], [], 3)[0]:
                raise SystemExit(
                    "Timeout after %d frames. Check ready IRQ, binding and "
                    "clocks." % i)
            buf = os.read(fd, FRAME.size)
            if len(buf) != FRAME.size:
                raise SystemExit(
                    "Short read or EOF at frame %d (%d bytes)" %
                    (i, len(buf)))
            frame = FRAME.unpack(buf)
            n = frame[1]
            if frame != expected(n):
                raise SystemExit(
                    "Mismatch at %d: got %r expected %r" %
                    (i, frame, expected(n)))
            if prev is not None and n != ((prev + 1) & MASK):
                raise SystemExit(
                    "Sequence discontinuity %d -> %d at index %d" %
                    (prev, n, i))
            if first is None:
                first = n
                start = time.monotonic()
            prev = n
        print("PASS %d consecutive dummy frames seq=%d..%d, read span=%.3fs" %
              (args.count, first, prev, time.monotonic()-start))
    finally:
        os.close(fd)


if __name__ == "__main__":
    run()
