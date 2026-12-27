#!/usr/bin/env bash
set -euo pipefail
test -f tools/sprint5/attitude.py
fw=firmware/stm32/cubeide_projects/sprint5-realtime-integration
elf=$fw/Release/sprint5-realtime-integration.elf
test -s "$elf" || { echo "Build Release and flash $elf first"; exit 1; }
mkdir -p "$HOME/s5-evidence"
out=$(mktemp -d "$HOME/s5-evidence/qualification-XXXXXXXX")
echo "Laptop evidence directory $out"
git rev-parse HEAD > "$out/revision"
git status --short > "$out/status"
git diff HEAD -- "$fw/Core" > "$out/firmware.diff"
sha256sum "$elf" > "$out/elf.sha256"
grep -m1 'arm-none-eabi-gcc' "$fw/Release/Core/Src/subdir.mk" > "$out/flags"
grep -q -- ' -Os ' "$out/flags" || { echo 'Check Release flags'; exit 1; }
trap 'echo "Laptop evidence directory $out"' EXIT
/usr/bin/python3 -s tools/sprint5/attitude.py --port "${PORT:-/dev/ttyACM0}" --wait-boot --csv "$out/attitude.csv" --raw "$out/uart.log"
