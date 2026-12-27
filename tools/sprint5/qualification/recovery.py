"""Review one bench fault experiment after copying the Jetson folder."""
import csv
import re
import sys
from pathlib import Path
from analyze import require, snapshots


def review(root):
    lines = (root/'uart.log').read_text(errors='replace').splitlines()
    require(sum('=== SPRINT 5 ' in s for s in lines) == 1, 'Boot count')
    tx = list(snapshots(lines))
    require(all(x[0] <= y[0] and x[4]['TO'] <= y[4]['TO']
                for x, y in zip(tx, tx[1:])), 'Restart or out-of-order log')
    anchors = []
    for label, count in [('baseline', 1200), ('recovered', 2000)]:
        p = root/'jetson'
        require('PASS %d consecutive frames' % count in
                (p/(label+'.txt')).read_text(), label+' failed')
        with (p/(label+'.csv')).open() as f:
            data = [list(map(int, r[1:])) for r in list(csv.reader(f))[1:]]
        require(len(data) == count and all(y[0] == x[0]+1 for x, y in
                zip(data, data[1:])), 'Incomplete '+label)
        byseq = {r[0]: r[1:] for r in data}
        points = [t for t in tx if t[0] in byseq]
        require(points and all([t[1]]+t[2] == byseq[t[0]] for t in points),
                'Missing overlap or mismatch in '+label)
        anchors.append(points)
    a, b = anchors[0][-1], anchors[1][0]
    require(b[0] > a[0] and b[3] > a[3], 'Expected forward progress')
    dt = b[4]['TO']-a[4]['TO']
    dr = b[4]['RST']-a[4]['RST']
    print('Timeout delta', dt, 'reset delta', dr)
    require(dt > 0 and dt == dr and b[4]['ERR'] == a[4]['ERR'],
            'Check fault interval')
    require(len(anchors[1]) >= 2 and
            all(t[4]['TO'] == b[4]['TO'] and t[4]['ERR'] == b[4]['ERR']
                for t in anchors[1]), 'Recovery unstable')
    states = [dict(re.findall(r'(\w+):(\d+)', s)) for s in lines
              if s.startswith('S5 STATE:3 ')]
    states = [s for s in states if a[3] <= int(s['SEQ']) <= anchors[1][-1][3]]
    require(len(states) >= 3 and all(s['SV'] == '1' and s['V'] == '1'
            for s in states), 'Invalid sensor or attitude')
    for field in ('EPOCH', 'QDROP', 'ERR', 'GAP'):
        require(len({s[field] for s in states}) == 1, field+' changed')
    print('PASS sampled recovery checks. Confirm Jetson injection counters '
          'and continuous UART manually.')


if __name__ == '__main__':
    try:
        review(Path(sys.argv[1]))
    except (ValueError, KeyError, OSError, IndexError) as err:
        sys.exit('INCOMPLETE or FAIL: '+str(err))
