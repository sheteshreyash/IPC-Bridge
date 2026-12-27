#!/usr/bin/env bash
set -euo pipefail
q=tools/sprint5/qualification
read -r -p 'Laptop evidence directory: ' out
read -r -p 'Jetson evidence directory: ' remote
[[ -s "$out/uart.log" && "$remote" =~ ^/home/shrey/s5-(smoke|t09|hour|wrap)-[a-zA-Z0-9]+$ ]] || exit 2
mkdir -p "$out/jetson"
scp "shrey@10.42.0.63:$remote/*" "$out/jetson/"
diff -u "$out/revision" "$out/jetson/revision" || echo 'REVIEW: Git revisions differ'
python3 "$q/analyze.py" "$out" | tee "$out/summary.txt"
python3 tools/sprint5/check_real.py --csv "$out/jetson/stream.csv" --uart "$out/uart.log" | tee "$out/overlap.txt"
if ! grep -qx smoke "$out/jetson/mode"; then
    python3 tools/sprint5/s5_profile.py "$out/uart.log" | tee "$out/profile.txt"
fi
(cd "$out"; find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS; sha256sum -c SHA256SUMS)
