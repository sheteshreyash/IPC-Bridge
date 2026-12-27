#!/usr/bin/env bash
# Recreate a candidate offline only from the previously tested CS0 board image.
set -euo pipefail
base=/boot/kernel_tegra210-p3448-0000-p3449-0000-b00-telem0-test.dtb
out=$(mktemp -d "$HOME/s5-dtb-check-XXXXXXXX")
file=$out/telem0-cs1.dtb
echo "$out"
cp "$base" "$file"
a=/spi@7000d400/spi@0
b=/spi@7000d400/spi@1
test "$(fdtget -t s "$file" "$a" compatible)" = ipc-bridge,telem0
test "$(fdtget -t s "$file" "$b" compatible)" = tegra-spidev
test "$(fdtget -t u "$file" "$a" reg)" = 0
test "$(fdtget -t u "$file" "$b" reg)" = 1
ready=$(fdtget -t x "$file" "$a" ready-gpios)
read -r ph pin flags extra <<< "$ready"
[[ $ph =~ ^[a-f0-9]+$ && $pin == c8 && $flags == 0 && -z $extra ]]
fdtput -t s "$file" "$a" status disabled
fdtput -t s "$file" "$b" compatible ipc-bridge,telem0
fdtput -t u "$file" "$b" spi-max-frequency 1000000
fdtput -t x "$file" "$b" ready-gpios "$ph" "$pin" "$flags"
fdtput -t s "$file" "$b" status okay
test "$(fdtget -t s "$file" "$a" status)" = disabled
test "$(fdtget -t x "$file" "$b" ready-gpios)" = "$ready"
fdtget -p "$file" "$b/controller-data" | grep -Fx nvidia,enable-hw-based-cs
sha256sum "$base" "$file" /boot/telem0-cs1.dtb | tee "$out/hashes"
cmp "$file" /boot/telem0-cs1.dtb
echo "1af058e9934aa2ec47d737f96ade5a94a2d71cda0a6aad8997bf9bfbf1741f2d  $file" | sha256sum -c -
