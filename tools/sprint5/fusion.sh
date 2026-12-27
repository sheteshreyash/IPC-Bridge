#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
f=firmware/stm32/cubeide_projects/sprint5-realtime-integration
build() {
    cc -std=c11 -O2 -Wall -Wextra -Werror -I"$f/Core/Inc" "$1" \
       "$f/Core/Src/attitude_estimator.c" "$f/Core/Src/sensor_calibration.c" \
       "$f/Core/Src/s5_attitude.c" "$f/Core/Src/s5_eskf.c" -lm -o "$d/run"
}
if [ "$#" -eq 1 ]; then
    build tools/sprint5/replay.c
    "$d/run" < "$1"
else
    for test in test_attitude test_s5_fusion test_eskf; do
        build "$f/tests/$test.c"
        "$d/run"
    done
fi
