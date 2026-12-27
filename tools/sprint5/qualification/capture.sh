#!/usr/bin/env bash
# Jetson only. Run from the project root.
set -euo pipefail
case "${1:-}" in
 smoke) n=3000; seconds=25 ;;
 t09) n=64000; seconds=600 ;;
 hour) n=380000; seconds=3600 ;;
 wrap) n=460000; seconds=4321 ;;
 *) echo 'Usage: bash tools/sprint5/qualification/capture.sh smoke|t09|hour|wrap'; exit 2 ;;
esac
test -f tools/sprint5/check_real.py
test -c /dev/telem0
dev=/sys/bus/spi/devices/spi0.1
test "$(readlink -e "$dev/driver")" = /sys/bus/spi/drivers/telem0
test -d /sys/module/telem0_driver
sudo -v
dir=$(mktemp -d "$HOME/s5-$1-XXXXXXXX")
echo "Jetson evidence directory $dir"
echo "$1" > "$dir/mode"
git rev-parse HEAD > "$dir/revision"
git status --short > "$dir/status"
uname -a > "$dir/kernel"
sha256sum /boot/telem0-cs1.dtb > "$dir/dtb.sha256"
python3 - "$dev" <<'PY' | tee "$dir/config"
import struct, sys
from pathlib import Path
p = Path(sys.argv[1]) / 'of_node'
def cells(name):
    b = (p/name).read_bytes()
    return struct.unpack('>' + 'I' * (len(b)//4), b)
ready = cells('ready-gpios')
print(p.resolve(), ready, cells('spi-max-frequency'))
if (p.resolve().name != 'spi@1' or cells('reg') != (1,) or
        cells('spi-max-frequency') != (1000000,) or ready[1:] != (200, 0)
        or (p/'compatible').read_bytes().rstrip(b'\0') != b'ipc-bridge,telem0'
        or not (p/'controller-data/nvidia,enable-hw-based-cs').exists()):
    sys.exit('Check live CS1 device tree')
PY
irq() { awk '/telem0/ {for(i=2; i<=NF && $i~/^[0-9]+$/; i++) s+=$i; found++} END{if(found!=1)exit 1; print s+0}' /proc/interrupts; }
snapshot() {
    irq > "$dir/$1.irq"
    cat "$dev/statistics/spi_sync" > "$dir/$1.sync"
    cat /proc/uptime > "$dir/$1.uptime"
    sudo -n dmesg | grep -Ei 'telem0|spi_sync|invalid packet' | tail -80 > "$dir/$1.log" || true
}
a=$(irq); sleep 2; b=$(irq)
echo "IRQ over two seconds: $a -> $b"
if (( b-a < 170 || b-a > 230 )); then echo 'Wait for STATE 3 and steady IRQs, then retry.'; exit 1; fi
args=()
if [[ $1 == wrap ]]; then args+=(--require-wrap); fi
sudo -v
snapshot before
python3 tools/sprint5/qualification/counters.py "$dir/counters.csv" &
monitor=$!
trap 'kill "$monitor" 2>/dev/null || true' EXIT
set +e
sudo -n python3 -u tools/sprint5/check_real.py --warmup 128 --count "$n" --min-seconds "$seconds" "${args[@]}" --csv "$dir/stream.csv" 2>&1 | tee "$dir/check.txt"
codes=("${PIPESTATUS[@]}")
set -e
echo "${codes[0]}" > "$dir/exit-code"
snapshot after
kill "$monitor"
trap - EXIT
wait "$monitor" || true
sudo -v
sudo -n dmesg | tail -250 > "$dir/kernel-tail.txt"
echo "Jetson evidence directory $dir"
test "${codes[0]}" = 0 && test "${codes[1]}" = 0 || exit 1
echo 'Capture complete. Keep UART running for 12 more seconds.'
