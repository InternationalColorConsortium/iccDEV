# Code Coverage and Timing Analysis

Use Clang source-based coverage to answer which source paths executed. Keep it
separate from sanitizer reproduction and throughput benchmarking: coverage,
sanitizer, optimization, and profiling flags all change runtime behavior.

## Deterministic Coverage Contract

Each raw profile filename must retain LLVM's binary signature and use a bounded
pool so repeated short-lived tools do not create thousands of files:

```bash
export LLVM_PROFILE_FILE="$PWD/out/coverage-profraw/run-%4m.profraw"
```

Generate the report with the repository helper. It groups pooled files by base
signature, merges each group exactly once through an input file, and matches the
result to its owning executable or shared library before calling `llvm-cov`:

```bash
LLVM_COV=llvm-cov-22 LLVM_PROFDATA=llvm-profdata-22 \
  Build/Cmake/Testing/iccdev-matched-coverage-report.sh \
    "$PWD/out/coverage-build" \
    "$PWD/out/coverage-profraw" \
    "$PWD/out/coverage-report"
```

Do not pass an unbounded profile list through a shell glob or through `xargs`
to `llvm-profdata merge -o fixed-name.profdata`. A glob can exceed the process
argument limit. GNU `xargs` can split the list into multiple merge processes,
and every process then overwrites the same output. Use `--input-files=<file>`
or a deliberately staged merge with unique intermediate outputs.

The report's TOTAL row is a module-matched aggregate. Headers instantiated in
more than one module can contribute to more than one module total, so establish
a new baseline after changing report topology. Require zero mismatched function
records, every profile signature matched, nonempty HTML, and nonempty LCOV.

Owner discovery deliberately probes each profile signature against every
candidate executable and shared library. An incompatible candidate can make
`llvm-cov` report mismatched function data even though the selected owner is
clean. The helper records every attempted pairing and its mismatch count in
`probe-candidates.tsv`; these rejected-candidate diagnostics are not accepted
coverage records. Candidate `llvm-cov` process failures remain in
`probe-command-failures.txt` for separate review. The `mismatch_count` gate
applies only to selected owners and must remain zero. Do not publish expected
candidate rejections as a directory of generic `.err` files or describe them
as clean report failures.

## CI Signal

`ci-code-coverage.yml` records environment metadata and millisecond phase
timings in the developer artifact. Its primary percentage is a broad
module-matched aggregate from legacy profile generation, the focused hybrid
CTest, and tool/profile exercises. It is not a full-CTest percentage.
The job summary reports rejected candidate probes separately from selected
report mismatches so neither count can be mistaken for the other.

The workflow also builds `build-test-binaries`, discovers the complete CTest
inventory, runs its granular tests while excluding `standalone-aggregate`, and
publishes a separate core-library report. That report selects only the four
build-tree IccProfLib, IccXML, IccJSON, and IccConnect signatures identified by
the already validated broad mapping. The earlier focused hybrid run writes to
`profraw/` and contributes only to the broad report; it is not merged into the
full-CTest phase's `profraw-full-ctest/` profiles. This keeps instrumented helper
executables, nested package rebuilds, and intentionally separate focused runs
from changing the denominator. The workflow reports both denominators; do not
combine or compare their percentages as though they were the same population.

The developer artifact includes a rendered copy of the recent-issue detector
matrix from `.github/ci/qa-detection-matrix.json`. Use its `coverage_role`
field to distinguish reachability evidence from a defect oracle. A covered line
can still contain a missed boundary, malformed-input, ownership, or numerical
defect when the executing test has no assertion for that behavior. Do not use a
coverage percentage, including 100 percent line coverage, as evidence that
CodeQL or a runtime gate should have reported a particular issue.

Required profile-generation scripts, both CTest gates, coverage
instrumentation, signature selection, and report construction fail the job.
Expected capability exits from `iccFromXml` and `iccRoundTrip` remain
separately counted review data. The artifact is uploaded with `always()` so a
failed run preserves partial logs and timing evidence.

Compare coverage only between runs using the same compiler, source revision,
test corpus, module-matching method, and build configuration. A material
coverage change with identical inputs is a correctness signal, not timing
jitter.

## Direct TIFF CLI Coverage

`Testing/Spectral/iccTiffDump.txt` and `Testing/Spectral/iccSpecSepToTiff.txt`
are lists of direct one-line invocations. Run the Dump list first because it
extracts profiles used by SpecSep. The `ci-code-coverage` workflow runs these
lists in separate bounded `%4m` raw-profile pools and publishes tool-owned
text, HTML, and LCOV reports under `coverage-report/spectral-cli/`. It also
reports the shared `TiffImg.cpp` helper separately for each executable. No
CTest profile enters these two direct-CLI denominators. The existing broad and
full-CTest reports retain their own profile pools and percentages.

The squashed `39bf36b` branch head passed
[CI coverage run 47961268076](https://github.com/InternationalColorConsortium/iccDEV/actions/runs/47961268076)
with 50 Dump and 90 SpecSep one-liners. On 2026-12-07, local commits
`a46cd3b`, `3fd0d8a`, `6cf87a5`, and `46987d7` passed all 78 Dump and 128 SpecSep
one-liners on Ubuntu 26.04 WSL2. Both measurements used Clang 22.1.2, Debug,
`ENABLE_COVERAGE=ON`,
`ENABLE_TOOLS=ON`, and `ICC_USE_ZLIB=ON`; the local build used
`ENABLE_TESTS=OFF` and Ninja with four build jobs. Each direct-CLI pool had
two matched signatures (the executable and `libIccProfLib2d.so`) and four
raw files per signature. Selected profile and HTML mismatch counts were zero.
The cross-object probe mismatches were rejected before reporting.
The new conformant bi-spectral, decode-failure, multi-IFD, and DeviceLink
fixtures also passed the direct lists on the same build: 80 Dump and 134
SpecSep one-liners.
`ci-code-coverage` is manual-only; its existing list steps and source-scoped
reports will consume these fixtures on the next dispatch of a pushed head.

| Tool-owned source | Lines, CI baseline to local | Functions, local | Branches, CI baseline to local |
| --- | ---: | ---: | ---: |
| `iccTiffDump.cpp` | 496/627 to 622/679 (91.61%; +126) | 18/18 (100%) | 229/368 to 303/384 (78.91%; +74) |
| `iccSpecSepToTiff.cpp` | 758/1036 to 878/1041 (84.34%; +120) | 25/25 (100%) | 436/652 to 501/654 (76.61%; +65) |
| `IccSpecSepSplit.cpp` | 204/240 to 214/240 (89.17%; +10) | 7/7 (100%) | 127/158 to 131/158 (82.91%; +4) |
| `IccSpecSepStaging.cpp` | 108/157 to 123/157 (78.34%; +15) | 8/8 (100%) | 54/90 to 63/90 (70.00%; +9) |
| SpecSep-owned total | 1070/1433 to 1215/1438 (84.49%; +145) | 40/40 (100%) | 617/900 to 695/902 (77.05%; +78) |

The NamedColor compatibility check adds five covered SpecSep lines and two
covered branches. [ICC.1:2022 §8.9](https://archive.color.org/specification/ICC.1-2022-05.pdf#page=44)
describes named-colour lists separately from process colour conversions;
rejecting them as raster sample profiles is an interoperability choice.
The Dump inventory fix adds 52 lines, 16 branches, and one
function to its denominator. It gathers all main-IFD metadata before writing
stdout, so a missing required field in a later IFD names the failing IFD
and field without emitting partial JSON. It caps retained SubIFD offsets
at 1,048,576 and returns an error if metadata allocation fails.

`TiffImg.cpp` is compiled into both executables but is not owned by either
CLI. Its separate Dump profile rose from 347 to 355/1148 lines (30.92%) and
109 to 116/816 branches (14.22%); it executed 19/34 functions. The SpecSep
profile rose from 870 to 889/1148 lines (77.44%) and 521 to 535/816
branches (65.56%); it executed 31/34 functions. The corrupt Deflate tile
adds three decoder lines and two branches beyond the 78/128-command local
baseline. The bi-spectral positive control adds no tool-owned lines, but
proves that a valid ICC.2 `bs0004` profile can be embedded, extracted
byte-for-byte, and reassembled with matching grayscale pixels. A numbered
two-main-IFD grayscale band with one standard SubIFD and a valid DeviceLink
rejection add 14 SpecSep-owned lines and six branches. Both refreshed
profile pools matched two executable/library signatures with zero selected
profile or HTML mismatches. Dump inspects metadata without decoding pixels,
so its unexecuted shared writer and decoder paths do not indicate a missing
Dump image.

The compact additions cover JPEG YCbCr subsampling, unknown TIFF tags, a
Mac-generated Adobe RGB profile, BigTIFF multi-IFDs, an IFD loop, the
257-band split limit, an invalid bi-spectral NamedColor profile, and an
eight-channel hybrid TIFF from the official ICS repository. The follow-up
adds float MinIsWhite rejection, libtiff's repaired ExtraSamples report,
maximum-width metadata, a missing required field in a later IFD, and
destination-path failures. The hybrid profile fails ICC validation, while
its decoded eight-band split and
reassembly preserve pixel values. [TIFF 6.0 ExtraSamples](https://printtechnologies.org/standards/files/tiff-v6.pdf#page=31)
marks its five trailing samples as unspecified; it does not define a general
spectral-channel mapping. The embedded ICC.2 profile's MCH8 device space
differs from its RGB parent, contrary to the
[ICC embedding technical note](https://archive.color.org/files/technotes/Embedding_an_ICC.2_profile_in_an_ICC.1_profile.pdf#page=2).
The direct commands exercise expected
errors, no-publish behavior, option and range parsing, profile validation,
and successful conversion. The new `bispectral/gray-bs0004.tif` uses a classic
grayscale carrier with the full ICC.2 profile in TIFF tag 34675; its
`iccDumpProfile -v` verdict is valid for version 5.00. It is an ICC.2 profile
fixture, not an ICS subclass example: the reviewed SpectralReflectance and
HybridMultiSpectralEncoding ICS documents require an `rs` PCS and no
bi-spectral range. The separate 184-byte `invalid/deflate-tile-adler-fail.tif`
has a readable IFD but an intentionally corrupt compressed tile, so split
fails during row-zero pixel decoding after staging and publishes no bands.
Neither file contains image watermark or unrelated metadata embeds. A
separate numbered multi-IFD/SubIFD band covers assembly warnings and IFD
selection; its reduced-resolution SubIFD is intentional image data. A valid
DeviceLink profile is rejected before embedding, as required by the profile
class. A SampleFormat value outside 1–6 is rejected by the linked libtiff
before Dump's unknown-value formatter runs; adding more malformed files with the
same behavior would not increase this baseline.

Images alone cannot execute private staging-directory open, rename, file
descriptor exhaustion, disk-write fault, or identity-race branches. Some
`GetSampleFormatDescription` `break` statements follow unconditional
`return` statements and are unreachable. Native Windows and macOS branches
must be measured on those platforms rather than counted as Ubuntu misses.
The current 100% tool-owned function coverage does not imply full line or
branch coverage, complete TIFF support, or pixel equality: use independent
decoded-sample comparisons for the latter.

## Fixture-Driven Coverage Changes

Choose new fixtures from uncovered functions or branches, then confirm their
paths with native tools. Compare before and after reports from the same build,
test selection, matched objects, and denominator. Record the SHA, raw-profile
and signature counts, mismatch count, and targeted file deltas; do not compare
a focused report with the workflow's full-CTest or broad-tool percentages.

## Local Configuration Timing

The timing driver builds isolated trees and runs the focused hybrid CTest in
interleaved rounds:

```bash
.github/scripts/iccdev-build-config-timing.py \
  --output-dir out/build-config-timing \
  --jobs 4 \
  --test-iterations 10
```

Defaults cover Debug, Release, RelWithDebInfo, MinSizeRel, coverage, and ASan.
Add `sanitizers` explicitly only when its additional instrumentation is needed.
The output includes raw JSONL observations, logs, environment metadata, CSV,
and Markdown summaries with mean, median, sample standard deviation,
coefficient of variation, minimum, maximum, spread, and p95.

Configure and build currently have one observation per invocation; do not infer
their variance from that row. Three test rounds are a smoke measurement. Use at
least ten interleaved test rounds for a useful local variance comparison, keep
the machine otherwise idle, fix the build job count, and retain the raw record
when reporting an outlier.

## Interpretation

- Prefer median and p95 for runner-duration planning; the mean is sensitive to
  isolated host contention.
- Use coefficient of variation to compare relative jitter between build
  configurations with different absolute runtimes.
- Treat load, available-memory, compiler, kernel, and job-count changes as
  possible confounders.
- Do not compare sanitizer or coverage timing to Release throughput as a
  performance regression test.
- Reproduce an apparent CI timing regression locally before changing timeouts
  or parallelism.

Workflow changes must pass the fixed-output batching checker in
`.github/scripts/preflight-safety-checks.sh`. The policy intentionally permits
streaming checksum and lint commands whose child outputs are accumulated by one
outer redirection.
