#!/usr/bin/env bash
set -euo pipefail
case "${1:-}" in
 t10) request=1; counter=paused; waittime=14 ;;
 t11) request=2; counter=coalesced; waittime=3 ;;
 *) echo 'Choose t10 or t11'; exit 2 ;;
esac
p=/sys/module/s5_bench/parameters
test -f "$p/inject"
test "$(readlink -e /sys/bus/spi/devices/spi0.1/driver/module)" = /sys/module/s5_bench
out=$(mktemp -d "$HOME/s5-$1-XXXXXXXX")
echo "$out"
sudo -v
read_stream() {
    sudo -n python3 -u tools/sprint5/check_real.py --warmup 128 --count "$2" --csv "$out/$1.csv" | tee "$out/$1.txt"
}
read_stream baseline 1200
cat "$p/stats" | tee "$out/before"
echo "$request" | sudo -n tee "$p/inject" > /dev/null
sleep "$waittime"
read_stream recovered 2000
cat "$p/stats" | tee "$out/after"
python3 - "$out" "$counter" <<'PY'
import sys
from pathlib import Path
def read(name):
    return dict(x.split('=') for x in (Path(sys.argv[1])/name).read_text().split())
a, b = read('before'), read('after')
delta = {k: int(b[k])-int(a[k]) for k in b}
print(delta)
if (delta[sys.argv[2]] <= 0 or delta['failed'] or delta['bad']
        or (sys.argv[2] == 'coalesced' and delta['stale_work'] != 1)):
    sys.exit('Fault injection or recovery unconfirmed')
PY
echo "Jetson side complete. Keep UART running another 12 seconds. $out"
