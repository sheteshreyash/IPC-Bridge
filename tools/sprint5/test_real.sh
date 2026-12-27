#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
cc -std=c11 -Wall -Wextra -Werror -Ishared -Ifirmware/stm32/cubeide_projects/sprint5-realtime-integration/Core/Inc tools/sprint5/test_real.c -o "$d/fixture" -lm
"$d/fixture" > "$d/test.bin"
python3 tools/sprint5/check_real.py "$d/test.bin" --count 1000 --warmup 2 --test still --csv "$d/c.csv"
echo 'S5_TX OK:1 SEQ:1 SRC:2 US:10000 MG:0,0,-1000 MDPS:-250,0,500' > "$d/log"
python3 tools/sprint5/check_real.py --csv "$d/c.csv" --uart "$d/log"
