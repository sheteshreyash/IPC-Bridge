# Repository and evidence audit

[Final report](sprint6.md) · [Reproduction](reproduce.md)

The supplied checkout on `feature/sprint6-system-evaluation` matched the Sprint 5 tag at `48e5473`. The tracked baseline contained 850 files. The original ZIP also included local Git history, IDE state and generated binaries. The documentation deliverable excludes these local files.

## Review findings

| Finding | Resolution |
| --- | --- |
| The README described endurance as pending | Report the two separate reader windows and the failed T09 attempt together. |
| General architecture pages mixed standalone firmware and future plans | Label earlier designs and point readers to the integrated data path. |
| A diagram caption called an illustrative waveform measured | Label the timing model and distinguish calculated wire time from observed latency. |
| CI notes mentioned obsolete flat paths | Identify the nested documentation checks and consolidated STM32 workflow. |
| The legacy device-tree overlay still uses CS0 | Keep the source unchanged. Direct readers to the CS1 instructions and external starting image requirement. |
| The Sprint 5 release text still described a draft | Identify the tagged baseline and link to this review. The tag itself remains unchanged. |

## Available evidence

The archived source, existing Sprint 5 reports and operator-supplied terminal summaries support this evaluation. The laptop inventory lists the following local directories. Paths are relative to `~/s5-evidence`. The raw files were outside the project ZIP.

| Capture | Directory | Evidence to retain |
| --- | --- | --- |
| Debug | `m6-t09-cs1-MOOpXJfU` | Jetson CSV, UART, profiling, overlap, revisions and checksums |
| Release | `m6-release-Os-dvbr8Yx0` | Jetson CSV, UART, paired angles, ELF and checksums |
| Restart | `m6-t10-recheck-hBtpOB6j` | Recovery CSV and matched UART packets |
| Pressure | `m6-t11-qnu6fNOO` | Reader result, kernel warnings, IRQ counts and interrupted UART |
| Qualification | `qualification-GyTOiqdj` | Laptop UART, flags, revision and firmware differences |

The [long-run record](../sprint5/bench_results.md) lists the Jetson directories separately. The supplied laptop inventory does not list the raw hour and wrap CSVs. Preserve them separately if still available. No raw logs, personal paths or binary artifacts are needed to read this report.

## Verified build artifacts

The local CubeIDE ELF files in the input archive produced the following SHA-256 values, matching the earlier terminal record.

```text
5627cfef02dd2a8756e89024412a3f8cdd3edb423040a8b1c2b5cc18336ac28d  Debug
d766675041d1b740cd7ec1fe12d97acbbeb50243ecf1cddcbc0802fe9ac51765  Release
```

The files establish the [reported section sizes](results.md). They cannot identify which binary was flashed for a particular endurance run. The host regression suite and three analysis tests passed on a clean export. The ARM cross-compiler was unavailable during this review.
