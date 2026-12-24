#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
sh tools/sprint5/test_dummy.sh
sh tools/sprint5/test_real.sh
sh tools/sprint5/fusion.sh
f=firmware/stm32/cubeide_projects/sprint5-realtime-integration
cc -std=c11 -Ishared -I"$f/Core/Inc" tools/sprint5/test_real.c -lm -o "$d/gen"
"$d/gen" > "$d/test.bin"
python3 tools/sprint5/check_real.py "$d/test.bin" --count 1000 --warmup 2 --require-wrap --csv "$d/data.csv"
if python3 tools/sprint5/check_real.py "$d/test.bin" --count 1000 --min-seconds 600 > "$d/negative" 2>&1; then exit 1; fi
grep -q 'shorter than requested' "$d/negative"
sh tools/sprint5/fusion.sh "$d/data.csv" > "$d/out.csv"
cc -std=c11 -Wall -Wextra -Werror -I"$f/Core/Inc" tools/sprint5/test_format.c -o "$d/format"
"$d/format" > "$d/log"
python3 tools/sprint5/attitude.py --log "$d/log" --csv "$d/att.csv"
python3 - "$d/att.csv" <<'PY'
import csv
import sys
with open(sys.argv[1]) as src:
    a, b = list(csv.DictReader(src))
assert a['er_md'] == '-1250' and a['mz_nt'] == '40000'
assert b['elapsed_ms'] == '250' and b['gap'] == '1'
print('PASS v1 firmware formatter, signed decoding, time wrap and lost frame marker')
PY
