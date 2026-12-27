"""Run from the repository root. Generated evidence is temporary."""
import contextlib
import csv
import io
import tempfile
import unittest
from pathlib import Path

import analyze


class Check(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = root = Path(tmp.name)
        j = root/'jetson'
        j.mkdir()
        (j/'mode').write_text('smoke')
        (j/'check.txt').write_text('PASS 3000 consecutive frames (stream)')
        (j/'exit-code').write_text('0')
        for name in ('irq', 'sync'):
            (j/('before.'+name)).write_text('10')
            (j/('after.'+name)).write_text('3138')
        (j/'counters.csv').write_text(
            'begin_ns,end_ns,irq,sync\n' + ''.join(
                f'{i*10000000+4000000},{i*10000000+4500000},{i+500},{i+500}\n'
                for i in range(50, 3000, 100)))
        log = ['=== SPRINT 5 M6 PROFILE ===']
        with (j/'stream.csv').open('w') as f, \
                (root/'attitude.csv').open('w') as a:
            w = csv.writer(f)
            w.writerow(
                'host_ns seq ts_us ax_mg ay_mg az_mg '
                'gx_mdps gy_mdps gz_mdps'.split()
            )
            a.write('seq,epoch,mahony_valid,eskf_valid,gap,eskf_errors\n')
            for n in range(3000):
                ts = (4290000000+n*10000) & analyze.MASK
                w.writerow([n*10000000, n, ts, 0, 0, -999, 1, 2, 3])
                if n % 100 == 0:
                    a.write('%s,1,1,1,0,0\n' % (n+1))
                if n % 500 == 0:
                    k = n+1
                    busy = int(n == 0)
                    log.extend([
                        f'S5_IPC REAL ARM:{k+busy} DONE:{k} TO:0 ERR:0 RST:0 '
                        f'NSS_LOW:0 BUSY:{busy} SKIP:0 STALE:0 REJ:0',
                        f'S5_TX OK:1 SEQ:{n} SRC:{k} US:{ts} '
                        f'MG:0,0,-999 MDPS:1,2,3'])
        self.log = root/'uart.log'
        self.log.write_text('\n'.join(log))

    def test_wrap_busy(self):
        with contextlib.redirect_stdout(io.StringIO()) as out:
            analyze.analyze(self.root)
        self.assertIn('wraps 1', out.getvalue())

    def test_faults(self):
        text = self.log.read_text()
        for before, after in [('MG:0', 'MG:1'), ('DONE:501', 'DONE:500'),
                              ('SKIP:0', 'SKIP:2'), ('TO:0', 'TO:1'),
                              ('ARM:2 ', 'ARM:8 '), ('M6 PROFILE', 'M5')]:
            self.log.write_text(text.replace(before, after, 1))
            with self.subTest(change=before), self.assertRaises(ValueError):
                analyze.analyze(self.root)

    def test_bad_sequence(self):
        f = self.root/'jetson/stream.csv'
        f.write_text(f.read_text().replace(',2501,', ',2500,', 1))
        with self.assertRaisesRegex(ValueError, 'Sequence'):
            analyze.analyze(self.root)


if __name__ == '__main__':
    unittest.main()
