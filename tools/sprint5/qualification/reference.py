"""Score a static interval against an independently measured relative pose."""
import csv
import math
import sys

if len(sys.argv) not in (6, 7):
    sys.exit('Usage: reference.py attitude.csv start_ms end_ms roll_deg '
             'pitch_deg [yaw_deg]')
start, end, *truth = map(float, sys.argv[2:])
if not all(math.isfinite(v) for v in (start, end, *truth)) or end <= start:
    sys.exit('Invalid interval or angles')
with open(sys.argv[1]) as stream:
    rows = [r for r in csv.DictReader(stream)
            if start <= int(r['elapsed_ms']) <= end]
if (len(rows) < 5 or len(set(r['epoch'] for r in rows)) != 1 or
        any(r['gap'] != '0' or r['mahony_valid'] != '1'
            or r['eskf_valid'] != '1' for r in rows)):
    sys.exit('Choose a continuous valid static interval with at least '
             'five pairs')
for prefix, name in [('m', 'Mahony'), ('e', 'ESKF')]:
    for axis, target in zip('rpy', truth):
        errors = [(int(r[prefix+axis+'_md'])/1000-target+180) % 360-180
                  for r in rows]
        print('%s %s n=%d signed mean %.3f RMSE %.3f peak absolute %.3f deg' %
              (name, axis, len(rows), sum(errors)/len(rows),
               math.sqrt(sum(x*x for x in errors)/len(rows)),
               max(map(abs, errors))))
