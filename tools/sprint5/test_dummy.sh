#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
projects=firmware/stm32/cubeide_projects
legacy=$projects/sprint3_h753zi/Core
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cc -std=c11 -Wall -Wextra -Werror -Ishared -I"$legacy/Inc" \
  -I"$projects/sprint5-realtime-integration/Core/Inc" \
  tools/sprint5/test_dummy.c "$legacy/Src/packet.c" -o "$tmp/check"
"$tmp/check" > "$tmp/frames"
python3 tools/sprint5/check_dummy.py "$tmp/frames"
