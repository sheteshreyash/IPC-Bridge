# Reproduce the review on Linux

[Final report](sprint6.md) · [Evidence inventory](audit.md)

## 1. Check the source without hardware

Start in the repository root with Git, Bash, a C11 compiler and Python 3. Use the Sprint 6 checkout for these notes. The implementation baseline is available at `v0.5-sprint5`.

```bash
git rev-parse --short HEAD
git status --short
sh tools/sprint5/verify.sh
python3 tools/sprint5/qualification/test_analysis.py
for script in tools/sprint5/qualification/*.sh; do
    bash -n "$script" || break
done
```

The host suite ends with the formatter, signed decoding, wrap and lost-frame marker check. The analysis suite reports three tests and OK. Fixture timing and synthetic estimator errors are separate from physical measurements. The Bash loop checks syntax only.

## 2. Recheck saved captures if available

Run on the laptop. These commands read existing evidence. Adjust the directory names for a different archive. The repository does not include the captures.

```bash
(
    set -eu
    debug="$HOME/s5-evidence/m6-t09-cs1-MOOpXJfU"
    release="$HOME/s5-evidence/m6-release-Os-dvbr8Yx0"
    (cd "$debug" && sha256sum -c SHA256SUMS)
    (cd "$release" && sha256sum -c SHA256SUMS)
    python3 tools/sprint5/check_real.py --csv "$debug/jetson/t09.csv" --uart "$debug/t09-uart.log"
    python3 tools/sprint5/check_real.py --csv "$release/jetson/release-test.csv" --uart "$release/uart.log"
    python3 tools/sprint5/s5_profile.py "$debug/t09-uart.log"
    python3 tools/sprint5/s5_profile.py "$release/uart.log"
)
```

Expect 126 and 23 matching UART packets respectively. Verify the profile windows against the [results](results.md). A manifest mismatch warrants investigation before using the files. The Debug T09 folder above is distinct from the later failed qualification attempt.

To render the archived Release angles with Matplotlib, use a fresh output directory.

```bash
out=$(mktemp -d) &&
/usr/bin/python3 -s tools/sprint5/attitude.py \
    --log "$HOME/s5-evidence/m6-release-Os-dvbr8Yx0/uart.log" \
    --csv "$out/replay.csv" --png "$out/attitude.png"
echo "$out"
```

## 3. Optional firmware build

The [STM32 workflow](../../../.github/workflows/stm32-build.yml) lists the GNU Arm compiler, binutils and newlib dependencies. With these installed, run

```bash
sh tools/sprint5/qualification/build_release.sh &&
(cd firmware/stm32/cubeide_projects/sprint5-realtime-integration &&
 sha256sum -c build/qualification-checksums.txt)
```

The headless build links for the H753 at -Os. Its artifacts are distinct from the archived CubeIDE binaries. Toolchain versions and build paths can change hashes.

## 4. Physical reproduction boundary

The [hardware guide](../sprint5/hardware_setup.md) and [M6 procedure](../sprint5/m6_implementation.md) document the tested setup. The CS1 preparation procedure depends on a board-specific starting image outside this repository. Keep the unresolved power sequencing issue in scope before attempting independent restarts. The [qualification guide](../sprint5/qualification.md) explains how to preserve synchronized evidence if testing resumes.
