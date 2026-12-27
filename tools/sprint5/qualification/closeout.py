"""Laptop only. Preserve the four Dec 27 Jetson runs and find UART overlaps."""
import csv
import hashlib
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

Q = Path(__file__).resolve().parent
TOOLS = Q.parent
RUNS = {'smoke': 's5-smoke-fHZCc5iE', 't09': 's5-t09-Xl8EYVtG',
        'hour': 's5-hour-05XnV2iL', 'wrap': 's5-wrap-w0wUSJL3'}
PAT = re.compile(r'S5_TX OK:1 SEQ:(\d+) SRC:\d+ US:(\d+) ')


def digest(p):
    h = hashlib.sha256()
    with p.open('rb') as stream:
        for chunk in iter(lambda: stream.read(1048576), b''):
            h.update(chunk)
    return h.hexdigest()


def run(mode, folder, logs, say):
    jet = folder/'jetson'
    name = RUNS[mode]
    say('\n'+mode+' '+name)
    if not jet.exists():
        subprocess.run(['scp', '-r', 'shrey@10.42.0.63:/home/shrey/'+name,
                        str(folder)], check=True)
        (folder/name).rename(jet)
    if (jet/'mode').read_text().strip() != mode:
        raise ValueError('Wrong run mode')
    say((jet/'check.txt').read_text().strip())
    rc = (jet/'exit-code').read_text().strip()
    say('Jetson checker exit '+rc)
    keys = set().union(*logs.values())
    found = set()
    prev = None
    gaps = wraps = n = 0
    with (jet/'stream.csv').open() as f:
        rows = csv.DictReader(f)
        for n, row in enumerate(rows, 1):
            host, seq, ts = map(
                int, [row['host_ns'], row['seq'], row['ts_us']])
            if (seq, ts) in keys:
                found.add((seq, ts))
            if prev:
                step = seq-prev[1]
                wraps += ts < prev[2]
                if step != 1:
                    gaps += 1
                    if gaps <= 10:
                        say('Gap %d -> %d, host %.3f ms, MCU %.3f ms' %
                            (prev[1], seq, (host-prev[0])/1e6,
                             ((ts-prev[2]) & 0xffffffff)/1000))
            prev = host, seq, ts
    say('CSV rows %d, sequence breaks %d, timestamp decreases %d' %
        (n, gaps, wraps))
    counters = jet/'counters.csv'
    if counters.exists():
        with counters.open() as f:
            samples = list(csv.DictReader(f))
        if samples:
            a, b = samples[0], samples[-1]
            say('Sampled IRQ / spi_sync deltas %d / %d (outer window)' %
                (int(b['irq'])-int(a['irq']), int(b['sync'])-int(a['sync'])))
    candidates = [(p, len(keys & found)) for p, keys in logs.items()
                  if keys & found]
    say('Matching laptop folders '+str([(p.name, k) for p, k in candidates]))
    if len(candidates) != 1:
        say('REVIEW missing or ambiguous UART evidence. Preserve this Jetson '
            'folder.')
        return
    local = candidates[0][0]
    for filename in ('uart.log', 'attitude.csv', 'revision', 'flags',
                     'elf.sha256', 'status', 'firmware.diff'):
        if (local/filename).is_file():
            shutil.copy2(local/filename, folder/filename)
    if (
        not (folder/'revision').exists()
        or not (jet/'revision').exists()
        or (folder/'revision').read_bytes() != (jet/'revision').read_bytes()
    ):
        say('REVIEW Git revisions missing or different')
    for label, args in [
        ('overlap', [TOOLS/'check_real.py', '--csv', jet/'stream.csv',
                     '--uart', folder/'uart.log']),
        ('aligned', [Q/'analyze.py', folder]),
        ('profile', [TOOLS/'s5_profile.py', folder/'uart.log']),
    ]:
        result = subprocess.run(
            [sys.executable]+list(map(str, args)),
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
        )
        (folder/(label+'.txt')).write_text(result.stdout)
        say('%s exit %s\n%s' %
            (label, result.returncode, result.stdout.strip()))


def main():
    home = Path.home()/'s5-evidence'
    if not (home/'qualification-GyTOiqdj'/'uart.log').is_file():
        sys.exit('Run on the laptop with the original '
                 'qualification-GyTOiqdj/uart.log present.')
    out = Path(tempfile.mkdtemp(prefix='s5-review-', dir=home))
    logs = {
        f.parent: set((int(a), int(b)) for a, b in PAT.findall(
            f.read_text(errors='replace')))
        for f in home.glob('qualification-*/uart.log')
    }
    with (out/'report.txt').open('w') as report:
        def say(line):
            print(line, flush=True)
            print(line, file=report, flush=True)
        say('Evidence review only. No automatic release verdict.')
        for mode in RUNS:
            folder = out/mode
            folder.mkdir()
            try:
                run(mode, folder, logs, say)
            except (OSError, ValueError, KeyError,
                    subprocess.CalledProcessError) as e:
                say('REVIEW '+str(e))
    with (out/'SHA256SUMS').open('w') as stream:
        for f in sorted(out.rglob('*')):
            if f.is_file() and f.name != 'SHA256SUMS':
                print(digest(f), ' '+str(f.relative_to(out)), file=stream)
    print('Review report:', out/'report.txt')


if __name__ == '__main__':
    main()
