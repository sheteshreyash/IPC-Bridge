"""Offline regression checks for the reader, stream, and actual HTTP handler."""
import csv
import json
import io
import os
import tempfile
import threading
import time
import unittest
from pathlib import Path
from types import SimpleNamespace
from server import Stream, Handler, MAGIC, MASK, HEADER, PACKET, decode, replay

AXES = [0, 0, -1000, -250, 0, 500]


class Checks(unittest.TestCase):
    def test_abi(self):
        raw = bytes.fromhex('4d4c4554 01000000 10270000 00000000 00000000 '
                            '18fcffff 06ffffff 00000000 f4010000')
        self.assertEqual(decode(raw), [1, 10000]+AXES)
        for bad in [raw[1:], bytes(36), PACKET.pack(MAGIC, 0, 0, *([-1000]*3+[-250]*3)),
                    PACKET.pack(MAGIC, 0, 0, 2001, *AXES[1:])]:
            with self.assertRaises(ValueError):
                decode(bad)

    def test_wrap_gap_reset(self):
        stream = Stream('Device', 1)
        for seq, stamp in [(93, 500), (MASK, 2**32-10000), (0, 0),
                           (1, 10000), (189, 1890000), (0, 0), (0, 0)]:
            stream.push([seq, stamp]+AXES, 2**55+1)
        data = stream.snapshot(0)
        self.assertEqual((data['count'], data['missing'], data['breaks'], data['wraps']),
                         (6, 187, 2, 1))
        self.assertEqual(data['rows'][1][:3], [10, False, str(2**55+1)])
        self.assertTrue(data['rows'][3][1])
        stream.last -= 2
        self.assertEqual(stream.snapshot(6)['state'], 'Stale')

    def test_history(self):
        stream = Stream('Device')
        for seq in range(4000):
            stream.push([seq, seq*10000]+AXES, seq*10000000)
        self.assertEqual(len(stream.snapshot(0)['rows']), 3200)
        self.assertTrue(stream.snapshot(1)['reset'])
        self.assertEqual(len(stream.snapshot(3995)['rows']), 5)
        self.assertEqual(stream.snapshot(4000)['hz'], 100)

    def test_pressure_csv(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'pressure.csv'
            with path.open('w') as output:
                writer = csv.writer(output)
                writer.writerow(['phase']+HEADER)
                for phase, seq in [('warmup', 11379), ('baseline', 43580), ('resume', 43768)]:
                    writer.writerow([phase, seq*10000000, seq, seq*10000]+AXES)
            stream = Stream('Replay')
            replay(stream, path, speed=0)
            self.assertEqual((stream.count, stream.missing), (2, 187))
            self.assertTrue(stream.finished)

    def request(self, stream, path):
        # Drive BaseHTTPRequestHandler without needing a network listener.
        read_fd, write_fd = os.pipe()
        response = os.fdopen(read_fd, 'rb')
        self.addCleanup(response.close)
        output = os.fdopen(write_fd, 'wb', buffering=0)
        request = io.BytesIO(('GET '+path+' HTTP/1.0\r\n\r\n').encode())
        peer = SimpleNamespace(makefile=lambda *args: request,
                               settimeout=lambda timeout: None, sendall=output.write)

        def run():
            with output:
                Handler(peer, ('local', 0), SimpleNamespace(stream=stream))

        threading.Thread(target=run, daemon=True).start()
        status = int(response.readline().split()[1])
        while response.readline().strip():
            pass
        return status, response

    def test_http(self):
        stream = Stream('Demo')
        for path in ['/', '/app.js', '/style.css']:
            status, body = self.request(stream, path)
            self.assertEqual(status, 200)
            self.assertTrue(body.readline().strip())
        self.assertEqual(self.request(stream, '/../server.py')[0], 404)
        stream.push([1, 10000]+AXES, 100)
        clients = [self.request(stream, '/events')[1] for i in range(2)]
        for client in clients:
            self.assertEqual(json.loads(client.readline()[6:])['count'], 1)
            client.readline()
        for i in range(2, 502):
            stream.push([i, i*10000]+AXES, i*100)
        # Leave viewer 0 unread and check viewer 1 still gets the latest data.
        deadline = time.monotonic()+2
        while time.monotonic() < deadline:
            event = json.loads(clients[1].readline()[6:])
            if event['count'] == 501:
                self.assertEqual(event['rows'][-1][3], 501)
                return
            clients[1].readline()
        self.fail('Second client stalled')


if __name__ == '__main__':
    unittest.main()
