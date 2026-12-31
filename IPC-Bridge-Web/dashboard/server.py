"""Read-only IPC Bridge bench monitor. Linux, Python 3.6+, no packages."""
import argparse
from collections import deque
import csv
import ctypes as ct
import fcntl
from http.server import BaseHTTPRequestHandler, HTTPServer
from itertools import islice
import json
import math
import os
from pathlib import Path
import select
from socketserver import ThreadingMixIn
import struct
import sys
import threading
import time

PACKET = struct.Struct('<III6i')
MAGIC = 0x54454C4D
MASK = 0xffffffff
HEADER = 'host_ns seq ts_us ax_mg ay_mg az_mg gx_mdps gy_mdps gz_mdps'.split()
DEVICE = '/dev/telem0'
STATIC = {'/': ('index.html', 'text/html; charset=utf-8'),
          '/model.js': ('model.js', 'text/javascript; charset=utf-8'),
          '/viewer.js': ('viewer.js', 'text/javascript; charset=utf-8'),
          '/app.js': ('app.js', 'text/javascript; charset=utf-8'),
          '/style.css': ('style.css', 'text/css; charset=utf-8')}


def decode(raw):
    if len(raw) != PACKET.size:
        raise ValueError('Incomplete packet')
    magic, seq, ts, *axes = PACKET.unpack(raw)
    if magic != MAGIC:
        raise ValueError('Invalid packet magic')
    dummy = [((seq*k) & MASK) % 2000 - 1000 for k in (7, 11, 13)]
    dummy += [((seq*k) & MASK) % 500 - 250 for k in (3, 5, 9)]
    if axes == dummy and ts == (seq * 10000 & MASK):
        raise ValueError('Dummy pattern detected. Check S5_IPC REAL on UART.')
    if max(map(abs, axes[:3])) > 2000 or max(map(abs, axes[3:])) > 550000:
        raise ValueError('Axis outside Sprint 5 range')
    return [seq, ts] + axes


class Pose:
    """One independent estimator per acquisition stream, shared across viewers."""

    def __init__(self, seconds):
        self.lib = ct.CDLL(str(Path(__file__).resolve().parent / 'build/pose.so'))
        self.lib.pose_create.argtypes = [ct.c_uint]
        self.lib.pose_create.restype = ct.c_void_p
        self.lib.pose_destroy.argtypes = [ct.c_void_p]
        self.lib.pose_destroy.restype = None
        self.lib.pose_step.argtypes = [ct.c_void_p, ct.c_uint, ct.POINTER(ct.c_int32),
                                       ct.POINTER(ct.c_float), ct.POINTER(ct.c_uint),
                                       ct.POINTER(ct.c_float)]
        self.handle = self.lib.pose_create(seconds * 1000)
        if not self.handle:
            raise MemoryError()
        self.epoch = self.previous = 0

    def __del__(self):
        if getattr(self, 'handle', None):
            self.lib.pose_destroy(self.handle)

    def step(self, dt_ms, axes):
        angles = (ct.c_float * 3)()
        quiet = ct.c_uint()
        orientation = (ct.c_float * 8)()
        state = self.lib.pose_step(self.handle, dt_ms, (ct.c_int32 * 6)(*axes),
                                   angles, ct.byref(quiet), orientation)
        if state and state != self.previous:
            self.epoch += 1
        self.previous = state
        rpy = [round(x, 3) for x in angles] if state else None
        rotations = [round(x, 7) for x in orientation] if state else None
        return [state, quiet.value, self.epoch, rpy, rotations]


class Stream:
    """One producer. Copy only references under the lock, never write sockets here."""
    def __init__(self, mode, warmup=0, settle=90):
        self.pose = Pose(settle)
        self.settle = settle
        self.lock = threading.Lock()
        self.mode = mode
        self.warmup = warmup
        self.samples = deque(maxlen=3200)
        self.intervals = deque(maxlen=200)
        self.count = self.missing = self.breaks = self.wraps = self.elapsed = 0
        self.last = None
        self.error = ''
        self.finished = False
        self.event = ''

    def push(self, data, host_ns):
        seq, ts = data[:2]
        with self.lock:
            if self.warmup:
                self.warmup -= 1
                return
            dt = 0
            broken = False
            if self.samples:
                prev, stamp = self.samples[-1][3:5]
                step = (seq - prev) & MASK
                dt = (ts - stamp) & MASK
                # The legacy ABI has no boot identifier. Segment suspect changes.
                if not (0 < step < 2**31 and 0 < dt < 2**31):
                    self.breaks += 1
                    self.event = 'Discontinuity at #{} · check for reset or duplicate'.format(seq)
                    self.elapsed += 10000
                    broken = True
                else:
                    self.elapsed += dt
                    self.wraps += int(ts < stamp)
                    if step > 1:
                        self.missing += step - 1
                        self.event = '#{} → #{} · {} missing IDs'.format(prev, seq, step-1)
                        broken = True
                    elif not 2000 <= dt <= 20000 or dt % 1000:
                        self.breaks += 1
                        self.event = 'Unexpected interval at #{} · {} µs'.format(seq, dt)
                        broken = True
                if host_ns - int(self.samples[-1][2]) > 1000000000 and not broken:
                    self.breaks += 1
                    self.event = 'Reader interruption at #{}'.format(seq)
                    broken = True
                if broken:
                    self.intervals.clear()
                else:
                    self.intervals.append(dt)
            self.last = time.monotonic()
            self.count += 1
            # Preserve the host counter as a string beyond JavaScript's safe integers.
            pose = self.pose.step(0 if broken else dt // 1000, data[2:])
            self.samples.append([self.elapsed / 1000, broken, str(host_ns)] + data + [pose])

    def snapshot(self, after):
        with self.lock:
            age = None if self.last is None else time.monotonic() - self.last
            state = ('Error' if self.error else 'Finished' if self.finished else
                     'Waiting' if age is None else 'Stale' if age > 1 else 'Streaming')
            rate = (round(len(self.intervals)*1e6 / sum(self.intervals), 2)
                    if self.intervals else None)
            size = min(len(self.samples), self.count - after)
            return dict(mode=self.mode, state=state, warmup=self.warmup, settle=self.settle,
                        age=None if age is None else round(age*1000),
                        count=self.count, missing=self.missing, breaks=self.breaks,
                        wraps=self.wraps, hz=rate, event=self.error or self.event,
                        reset=(after == 0 or size < self.count - after),
                        rows=list(islice(reversed(self.samples), size))[::-1])


def read_device(stream, fd):
    while True:
        if select.select([fd], [], [], 1)[0]:
            raw = os.read(fd, PACKET.size)
            received = int(time.monotonic()*1e9)
            stream.push(decode(raw), received)


def replay(stream, path, speed=1):
    with open(path, newline='') as source:
        reader = csv.DictReader(source)
        if reader.fieldnames not in (HEADER, ['phase'] + HEADER):
            raise ValueError('Expected check_real.py or t11_reader.py CSV')
        first = None
        start = time.monotonic()
        for row in reader:
            if row.get('phase') == 'warmup':
                continue
            host, *words = [int(row[key]) for key in HEADER]
            data = decode(PACKET.pack(MAGIC, *words))
            if first is None:
                first = previous = host
            if host < previous:
                raise ValueError('Host time moved backwards')
            previous = host
            if speed:
                time.sleep(max(0, start + (host-first)/1e9/speed - time.monotonic()))
            stream.push(data, host)
        if first is None:
            raise ValueError('No samples after warmup')
        stream.finished = True


def motion(t):
    """Known ZYX trajectory, including body rates consistent with yaw motion."""
    r, p = .52 * math.sin(t), .35 * math.sin(t * 1.4)
    dr, dp, dy = .52 * math.cos(t), .49 * math.cos(t*1.4), .66 * math.cos(t*.55)
    if t <= 0:
        dr = dp = dy = 0
        r = p = 0
    cr, sr, cp, sp = math.cos(r), math.sin(r), math.cos(p), math.sin(p)
    axes = [-sp, sr*cp, cr*cp]
    rate = [dr-dy*sp, dp*cr+dy*sr*cp, -dp*sr+dy*cr*cp]
    return [round(x*1000) for x in axes] + [round(math.degrees(x)*1000) for x in rate]


def demo(stream):
    start = time.monotonic()
    seq = 0
    while True:
        t = seq / 100
        time.sleep(max(0, start + t - time.monotonic()))
        data = [seq & MASK, (seq*10000) & MASK] + motion(t-2)
        stream.push(data, int(time.monotonic()*1e9))
        seq += 1


class Handler(BaseHTTPRequestHandler):
    timeout = 5

    def log_message(self, *args):
        pass

    def do_GET(self):
        try:
            self.serve()
        except OSError:
            pass  # A disconnected or slow viewer has no effect on acquisition.

    def serve(self):
        if self.path in STATIC:
            name, mime = STATIC[self.path]
            body = Path(__file__).with_name(name).read_bytes()
        elif self.path == '/events':
            body, mime = None, 'text/event-stream'
        else:
            self.send_error(404)
            return
        self.send_response(200)
        self.send_header('Content-Type', mime)
        self.send_header('Cache-Control', 'no-store')
        self.send_header('X-Content-Type-Options', 'nosniff')
        self.send_header('Content-Security-Policy',
                         "default-src 'self'; frame-ancestors 'none'; object-src 'none'")
        if body is not None:
            self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        if body is not None:
            self.wfile.write(body)
            return
        after = 0
        while True:
            snap = self.server.stream.snapshot(after)
            after = snap['count']
            message = json.dumps(snap, separators=(',', ':'))
            self.wfile.write(('data: ' + message + '\n\n').encode())
            self.wfile.flush()
            time.sleep(.05 if snap['rows'] else .25)


class Server(ThreadingMixIn, HTTPServer):
    daemon_threads = True


def main():
    p = argparse.ArgumentParser(description=__doc__)
    src = p.add_mutually_exclusive_group(required=True)
    src.add_argument('--demo', action='store_true', help='synthetic motion')
    src.add_argument('--replay', type=Path, metavar='CSV')
    src.add_argument('--live', action='store_true', help='sole reader of /dev/telem0')
    p.add_argument('--bind', default='127.0.0.1', help='private bench IP or loopback')
    p.add_argument('--port', type=int, default=8080)
    p.add_argument('--settle-seconds', type=int, default=90, help='still time for reference lock (1–600)')
    args = p.parse_args()
    if not 1 <= args.settle_seconds <= 600:
        p.error('settle time must be 1 to 600 seconds')
    if not (Path(__file__).resolve().parent / 'build/pose.so').is_file():
        p.error('Run make in IPC-Bridge-Web/dashboard on this machine first.')
    stream = Stream('Device' if args.live else 'Replay' if args.replay else 'Demo',
                    128 if args.live else 0, 2 if args.demo else args.settle_seconds)
    with Server((args.bind, args.port), Handler) as server:
        server.stream = stream
        if args.live:
            fd = os.open(DEVICE, os.O_RDONLY)
            fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
        elif args.replay and not args.replay.is_file():
            p.error('Capture file does not exist')

        def produce():
            try:
                if args.live:
                    read_device(stream, fd)
                elif args.replay:
                    replay(stream, args.replay)
                else:
                    demo(stream)
            except Exception as error:
                # Keep local path names and OS diagnostics off the web page.
                stream.error = str(error) if isinstance(error, ValueError) else 'Read failed. Check server terminal.'
                print(error, file=sys.stderr, flush=True)

        threading.Thread(target=produce, daemon=True).start()
        print('{} · http://{}:{} · Ctrl+C to stop'.format(
            stream.mode, *server.server_address), flush=True)
        server.serve_forever()


if __name__ == '__main__':
    try:
        main()
    except KeyboardInterrupt:
        pass
    except OSError as exc:
        sys.exit(str(exc))
