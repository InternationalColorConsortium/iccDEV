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
are lists of direct one-line invocations, currently 63 and 80 lines. Run the
Dump list first because it extracts profiles used by SpecSep. The
`ci-code-coverage` workflow runs each list under
`bash --noprofile --norc -e -u -o pipefail` in one scratch `Testing/`
directory, in separate bounded `%4m` raw-profile pools, and publishes
tool-owned text, HTML, and LCOV reports under `coverage-report/spectral-cli/`.
It also reports the shared `TiffImg.cpp` helper separately for each
executable. No CTest profile enters these two direct-CLI denominators. The
existing broad and full-CTest reports retain their own profile pools and
percentages. `Testing/Spectral/README.md` has the local scratch recipe.

Every line must exit 0, because a failing line stops its list and the
instrumented run that feeds the report. The lists therefore cannot exercise
rejections. Rejection-only fixtures stay in `Testing/Spectral/invalid/` and
are run by hand; the README there tabulates each command and its observed
exit code. A CTest that drives only tool-owned code also moves none of the
three reports, because the full-CTest report counts only the IccProfLib,
IccXML, IccJSON, and IccConnect libraries.

Measured with the workflow's method on one local build (Clang 22.1.2, Debug,
`ENABLE_COVERAGE=ON`, `ENABLE_TOOLS=ON`, Ninja), with four `%4m` raw files per
signature and each tool's profiles selected by binary id, the current list
additions changed the direct-CLI reports as follows. The source, build, and
fixtures are identical before and after; only list lines differ. Each cell is
covered before to after, over the report total.

| Report | Regions | Functions | Lines | Branches |
| --- | ---: | ---: | ---: | ---: |
| `iccTiffDump.cpp` | 481 to 488 / 604 | 17 / 18 | 549 / 692 | 266 to 274 / 390 |
| `iccSpecSepToTiff.cpp` | 755 to 759 / 1045 | 22 / 25 | 676 to 680 / 1045 | 427 to 430 / 656 |
| `IccSpecSepSplit.cpp` | 184 / 235 | 5 / 7 | 149 / 246 | 113 / 164 |
| `IccSpecSepStaging.cpp` | 104 / 154 | 8 / 8 | 89 / 157 | 45 / 90 |
| `TiffImg.cpp`, Dump profile | 275 to 281 / 1501 | 18 / 42 | 341 to 345 / 1419 | 107 to 111 / 1048 |
| `TiffImg.cpp`, SpecSep profile | 1108 to 1137 / 1501 | 33 / 42 | 963 to 975 / 1419 | 581 to 601 / 1048 |

The added Dump lines inspect a 257-band image, print evidence JSON for a
volume with `TileDepth` 1, and list the main-IFD inventory of that volume, of
an image with unknown TIFF tags, and of a profiled RGBA image. The added
SpecSep lines split the 81-band cow with `--all-ifds`, assemble tiled 64-bit
RGB and 32-bit RGBA outputs, an LZW 32-bit RGBA output, separated planes that
embed the bi-spectral profile, and a 32 x 16 tiled BigTIFF, and rebuild a
depth-tiled volume under `ICCDEV_TIFF_MAX_DECODE_MIB=1`. Candidates that added
no covered region, line, function, or branch to either report were not kept: a
Matteing-only TIFF reaches the same absent-tag branch as
`invalid/rgba-missing-extras.tif`, a tall multi-strip band and further
orientation images only repeat paths that carry the value through, and
splitting images with a corrupt embedded profile adds nothing because split
never reads the profile.

`TiffImg.cpp` is compiled into both executables but is not owned by either
CLI. Dump inspects metadata without decoding pixels, so its unexecuted shared
writer and decoder paths do not indicate a missing Dump image. A SampleFormat
value outside 1-6 is rejected by the linked libtiff before Dump's
unknown-value formatter runs, so more malformed files with that behavior would
not raise these reports.

Images alone cannot execute private staging-directory open, rename, file
descriptor exhaustion, disk-write fault, or identity-race branches. Some
`GetSampleFormatDescription` `break` statements follow unconditional
`return` statements and are unreachable. Native Windows and macOS branches
must be measured on those platforms rather than counted as Ubuntu misses.
Function coverage (17 of 18 in `iccTiffDump.cpp`, 35 of 40 across the SpecSep
sources in the table above) does not imply full line or branch coverage,
complete TIFF support, or pixel equality: use independent decoded-sample
comparisons for the latter.

## Fixture-Driven Coverage Changes

Choose new fixtures from uncovered functions or branches, then confirm their
paths with native tools. Compare before and after reports from the same build,
test selection, matched objects, and denominator. Record the SHA, raw-profile
and signature counts, mismatch count, and targeted file deltas; do not compare
a focused report with the workflow's full-CTest or broad-tool percentages.

A CTest registration counts as a coverage addition only when the matching
report moves. Registering `iccdev.tiff-tiles` (the tiled TIFF and IccConnect
tile-geometry check) is an example: replicating the full-CTest core-library
report locally before and after the registration changed it as follows, all in
`IccConnect/IccLibConnect/IccCmmConfig.cpp`, where the `dstTileWidth`,
`dstTileHeight`, and `dstBigTiff` keys are parsed.

| Full-CTest core libraries | Regions | Functions | Lines | Branches |
| --- | ---: | ---: | ---: | ---: |
| Without `iccdev.tiff-tiles` (302 tests) | 30268 / 49994 | 2896 / 6241 | 37152 / 67276 | 18403 / 34885 |
| With `iccdev.tiff-tiles` | 30312 / 49994 | 2898 / 6241 | 37191 / 67276 | 18439 / 34885 |

The replica's run without the registration gives 60.54 percent regions, 46.40
functions, 55.22 lines, and 52.75 branches, within 0.04 percentage points of the
workflow's published master figures (60.55, 46.44, 55.25, and 52.78). The same
registration is not measurable in either direct-CLI report, so it is not part of
those denominators.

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
