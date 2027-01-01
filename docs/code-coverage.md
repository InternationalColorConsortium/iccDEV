# Code coverage

`ci-code-coverage.yml` builds the selected ICC command line tools with Clang
coverage instrumentation and runs CLI and native CTests with
`ctest -V`. Each direct CLI test names the target binary and its literal arguments
in `Build/Cmake/Testing/ToolCoverage.cmake` or an issue-specific CMake file.
The CTest count includes fixture setup and CMake assertions. The JUnit report
retains up to 64 KiB per passing test so validation and PAWG verdicts fit.
See the verbose job log or `LastTest.log` for longer output. A CTest verdict depends on the
test properties, including any required output pattern. Use the direct CLI
to verify a process exit status.
`ENABLE_TESTS=ON` includes the Testing definitions; `ICCDEV_ENABLE_CTEST=ON`
registers these direct CLI invocations without adding an IDE subproject.

The workflow also runs the named `Testing/` CLI exercises in a copied tree so
their generated files cannot change the checkout. Its report keeps CTest-only
and combined coverage separate. It matches raw profiles to ELF build IDs
before merging, then reports each core library and built CLI executable from
`llvm-cov`. Library metrics use each library source tree; CLI metrics use each
executable's source directory. Linked libraries and shared sources outside
that directory are reported separately or excluded. The workflow fails if a
built command line tool has no matched profile or is missing from the CLI table.
Both CTest and combined totals require all four libraries. The #2385
`iccApplyProfiles` invocation loads `IccConnect2`. Losing its profile would
otherwise remove that library from the CTest denominator.
The native D50 and PRMG tests emit separate profiles for their executables
and `IccProfLib2`. The workflow records each test executable's ELF build ID
and raw profile in `ctest/test-executables.tsv` and counts the library
coverage in both reports. Test code stays outside product totals. An
unmatched build ID still fails the job.

Clang coverage builds use atomic counters so threaded tools retain consistent
branch totals.
The coverage preset is a Debug build without sanitizers. A local Clang 22
comparison of Debug, Release, RelWithDebInfo, MinSizeRel, and Debug with ASan
and UBSan measured the same covered source paths. Totals differed by at most
0.03 percentage points, from header inline and implicit functions that
optimized builds omit or count in another binary. The optimized builds
compiled more slowly, and the sanitizer build used about 70% more CPU for the
Testing scripts. With atomic counters, `-threads 0` applies are no faster than
one thread, so the applies in `hybrid/BuildAndTest.sh` dominate the job time
for every build type.
The CLI table gives covered and total lines so the denominator is explicit.
The Actions summary and `report.md` show measured coverage, JUnit counts
and script or group statuses. The evidence artifact also contains tool logs,
profile maps, detailed QA results and text reports. Download the separate
`iccdev-code-coverage-html` artifact and open `index.html` to browse annotated
source coverage. The evidence artifact omits the duplicate HTML tree. A script's
exit status and coverage show execution; they do not establish tool correctness.
Judge a defect with the affected command line tool's raw output and exit status,
without script code assigning a separate verdict.

The workflow measures and reports coverage; it does not gate on test results.
Steps that exercise code source `.github/scripts/coverage-report-only.sh`,
which turns every failed check, CTest failure, Testing script status and tool
exit (including signals) into a `ci-code-coverage report-only` warning
annotation and continues. Each step ends with `[OK] All report-only checks
matched.` or `[WARN] N report-only check(s) did not match.` Only failures that
prevent measurement stop the job: build or install errors, missing or
unmatched raw profiles, `llvm-cov` warnings, and invalid values bound for the
summary.

`RunTests.sh` also exercises `iccApplyToLink` and `iccFromCube` after profile
creation. Each Testing script, including both MCS preview scripts, must
succeed. A failure is reported as a warning; the evidence artifact retains the log
and the script's exit status in `coverage-report/scripts/status.tsv`.
The same table records elapsed milliseconds (10 ms resolution) and log bytes.
Status 0 includes expected rejections. The hybrid script also writes profiles
with known device space mismatches (#2781). The `faults` group succeeds when
all three simulated failures return status 1 and meet the output checks.

## Interpolation and CLI output

For #1199, `scripts/Format/` holds both localized text exports and the
four ICC profiles from import and reimport. Compare the JSON records with
the authored fixture and check the XML hex values for `T]]>`, U+0001 and
U+0000. The four profiles must match byte for byte. In `RunTests.log`,
both the description and the dictionary must show `A\x00B` and `A\x01B`.

For #3218, `scripts/Format/` holds the two metadata profiles, the exported
XML and JSON, and both profiles after reimport. The job checks the numeric
flare in both documents, compares all four profiles byte for byte and
requires both `meas` dumps in `RunTests.log` to show `0x0000028F`.
Comparing files alone would miss both readers replacing the value with zero.

The coverage job checks the four-byte rendering intent at offset 64
(ICC.1:2022 Table 23 and ICC.2:2023 Table 20). The generated RGB links
record perceptual (0) and the Lab-to-RGB links record saturation (2) in
both v4 and v5. The sRGB source has no `B2A2`, so these links exercise
the perceptual table fallback. The v4 saturation link must round-trip
byte for byte through XML and JSON. Cube text carries the sampled values
without an ICC header or rendering-intent field.

For #2387, the metadata and format-feature XML fixtures use the names
`Media-relative colorimetric` (1) and `ICC-absolute colorimetric` (3).
Their ICC headers must match the JSON imports. The profile ID alone cannot
detect a changed intent. The gray input and the two format fixtures
exercise measurement geometries 0 (unknown), 1 (0/45 or 45/0) and
2 (0/d or d/0). For #3294, the PAWG log must print the unknown intent
`0xF3000000` as unsigned decimal `4076863488`.

For #3096 and #3231, `scripts/Cube/` holds the generated tables, aRGB
profiles and JSON, and exported links. The replay checks both interpolation
modes at all 125 pairwise grid points, the three imported precision-zero
domain curves, V4 xCLR links with their required colorant tables, V5 links
without legacy tables and all 4,913 aRGB triplets after a JSON round trip.
The checker reads the five xCLR binaries independently of the dump text.
It checks their headers, tag directories and required tags. For V4 it checks
the input and output tables against the xCLR endpoints, including type,
reserved bytes, count, record length and unique padded ASCII names
(ICC.1:2022 section 8.6 and Table 34). The V5 fixtures use `A2B0` and omit
the legacy tables. ICC.2:2023 section 8.6 also allows `D2B0`.
Check the rejection diagnostics in `RunBadTests.log`.
Under `combined/tools/`, the `-functions.txt` and `-branches.txt` files for
`iccApplyToLink` and `iccFromCube` show which code ran. A zero count alone
cannot establish that a path is unreachable.

For #3225, `scripts/CLUT/` holds the XML and JSON profile pair, the
pairwise cube conversion, both sample files and ICC checksums. The workflow
checks all 15 outputs for six strict RGB orderings in each mode. `scripts/nonlinear15.tsv` pairs the traced command in
`RunTests.log` with the expected and measured first channel for each row.
The product and minimum are exact. The remaining channels use an absolute
error limit of 1e-7 for float rounding. The pairwise cube checks all three
axis comparisons, including the two larger coordinates, plus corners and ties.

For #3227, `scripts/apply-summary.md` and the Apply precision section of
`report.md` report column alignment, profile requests and sample comparisons.
The calculator trace must include all three
input and output values at four decimals. The evidence includes Search and Silver
replay JSON, both hybrid JSON and text pairs, and `ReverseBands.icc`.
The hybrid check compares 72 reflectances at four decimals and allows
0.01 percentage point of CMYK round-trip error. Silver checks 36 shared
wavelengths on the 401-channel grid. Reversed device channels must omit
the ascending wavelength label. Replay the checks from the repository root
with `python3 .github/scripts/check-apply-coverage.py coverage-report/scripts`.
The checker is report-only: drift prints `[WARN]` lines in `apply-summary.md`
and workflow warning annotations.

Separate AVX2 and AVX-512 builds replay the same ICC bytes. Check
`scripts/avx2/` and `scripts/avx512/` for dispatch counters and annotated
source in `interpolation.txt`. Each tetrahedral calculation writes 15
channels. Only linear mode uses SIMD. Each build records its runtime kernel
in `dispatch.txt`. The evidence artifact keeps the interpolation and CLI
results. The summary reports the observed kernel and marks native execution
unverified after fallback or incomplete measurement. Isolated builds do not
contribute to combined coverage.

`RunBadTests.sh` runs the selected malformed inputs in `Testing/BadTests/`.
Each CLI invocation prints its raw output and exact exit status, and the script
stops if a status changes. The workflow also checks that `iccToXml` rejected
the malformed named-color profile while reading it. A missing file produces
the same exit status.

## Incremental coverage

The benchmark suite must run every case without skips. After the nine
standard scripts, the workflow runs four optional modes of
`RunTests.sh` in the same staged tree. The default coverage job runs all four.
Each group has a two-minute limit.

| Group | Checks |
|---|---|
| `--coverage-formats` | Compare ICC bytes through spectral and float DeviceLink XML and named-color JSON. Check RGB grid order and precision for ordinary and wide-domain cubes. Assess the bidirectional matrix/TRC display profile with `iccRoundTrip`. Expect two spectral luminance warnings, the D50-adapted display's negative red Z warning and a valid format-feature dump. |
| `--coverage-apply` | Run `iccApplySearch` on v4 RGB matrix/TRC and v2 grayscale ramps. Match one- and two-thread sRGB to CMYK checksums at 257 pixels, split 129/128. With two timed repeats the median averages both rates. The benchmark suite uses one repeat. Apply the named sRGB encoding with local overrides. Exercise TIFF page selection, three-row 8CLR strips, grayscale base conversion and a planar CMYK BigTIFF round trip. |
| `--coverage-plots` | Parse graph and visualization JSON, check image lengths and verify both three-page PDFs. |
| `--coverage-carriers` | Compare PNG and JPEG embedded ICC bytes and verify the HEIF extraction digest. Stage `valid-prof.heic` from the HEIF CI fixtures in `Testing/CLI/` first. |

For #3293, `JsonCli/automatic-intent.json` omits both intents. The input
profile prefers relative, while the output profile prefers perceptual.
Automatic output selection inherits the input intent. The job checks the
16-bit RGB result (32051, 32054, 32053) for mid-gray and compares the
TIFF byte for byte with an explicit relative/relative conversion. Inverse
search uses the destination profile as a forward input, so an omitted
destination intent there uses that profile's own header.

For #1993, `iccApplyNamedCmm` runs in `Encoding/` so `rfnm` can resolve
the sRGB base profile. The `cept` tag supplies two overrides (ICC.2:2023
section 8.7). This exercises the conversion path. The resulting RGB values
have no independent numerical check here.

The converted LCD fixture has red Z = -71/65536 (-0.0010833740234375).
Independent spectral integration and Bradford adaptation reproduce all nine
encoded matrix values. [ICC.1:2022](https://github.com/xsscx/research/blob/main/docs/iccDEV/specifications/ICC.1-2022-05.pdf)
6.3.4.2 Note 4 permits negative PCSXYZ values; see also 9.2.46 and Annex E.3.
The workflow accepts only the three named warnings and rejects any additional warning.

The two-profile perceptual chain generates RGB DeviceLinks and a 17³ Cube.
The job matches every red-fastest Cube row to the blue-fastest ICC CLUT
entry. It compares the printed decimal values with absolute limits of
6e-7 for the direct link and 1e-7 after reimport. The 20³ grid checks for
intermediate float32 overflow at ±9.9e36. For this chain, each half-axis clips to
one endpoint. Verify all 8,000 triples against the corresponding corners
of the ordinary grid, the reimported CLUT and its input curves.
`scripts/Cube/` contains the Cube text, CLUT XML and maximum errors.

For an end-to-end manual recipe, see
[XML, JSON and Cube interoperability](https://github.com/InternationalColorConsortium/iccDEV/blob/master/Testing/README.md#xml-json-and-cube-interoperability).
Serialization checks compare ICC bytes and authored tag values. Application
checks compare samples against an independent formula or reference. PAWG
and validation verdicts assess the profile separately. `iccRoundTrip` assesses
device-to-PCS-to-device transforms and requires both directions; it does
not test file serialization or apply universally to DeviceLinks.

The format-feature display fixture exercises bidirectional transforms and
copies its authored optional tags into the CMM.
Its `iccRoundTrip` output in `scripts/formats.log` must report relative
colorimetric intent, two printed mean Delta E values of 0.00, two maxima of
0.01 and 198,318 PRMG samples. The sample count comes from the tool's
0.01-step PCS grid and the ICC.1:2022 Table 9 chroma boundary, including
the endpoints at L* = 3.1373 and 100. These are fixture-specific regression values
at the tool's printed precision, not ICC conformance thresholds. A same-build
Clang 22 comparison for #3293 measured 47 additional library lines and no new
CLI lines from this call. Cube-to-XML/JSON reimports and their applications
preserved the pairwise fixture's bytes and all 72 checked output components,
but added no lines, regions, functions or branches. That recipe remains a
manual check without adding CI commands or inputs.

For #3317 and #3318 the offline run uses the checked-in FOGRA39 fixture
with explicit relative colorimetric intent and MPE disabled. It checks both
means, all five PRMG counts and percentages, and the total in
`scripts/roundtrip.log`. The native `iccdev.prmg-table-9` CTest checks the
exact lightness endpoints missed by the sampled grid and interpolation
between L* = 95 and 100.

The workflow enables `ICCDEV_ENABLE_TELEMETRY` for the four Apply tools.
`scripts/apply-rates.log` records their fractional millisecond timings.
The MATLAB checks use the same CLI arguments to compare rates with the
record, pixel and grid counts. Compare coverage with telemetry enabled
on both builds because this option changes the number of compiled lines.

`combined/line-gains.tsv` gives the line denominator, baseline covered lines
and successive gains for each ELF object. The baseline includes CTests,
the initial HEIF inspection and the nine standard scripts. Each new line counts
once per object in the first group to reach it. Add library and CLI gains to
their own previous totals. For example, `carriers` can reach new PNG, JPEG
and HEIF tool lines even when the library total stays unchanged. Combined
totals include all groups through `faults`. The CLI sum can count shared
source in multiple executables. Compare covered and total counts on the
same build and inputs. Rounded percentages can hide a one-branch change.

The scripts exercise a valid `-ENV` and `-PCC` chain and reject a missing
profile, misplaced options, invalid signature lengths and unsupported
benchmark thread counts. Out-of-range and non-finite results must leave no
Cube file. The separate `faults` row measures GDB simulations of a failed
`CIccApplyCmm::InitPixel()` during Cube export and benchmark warm-up.
The exporter must leave no file and the benchmark must omit timings and
checksums for each failed setting.

### Optional ICC Registry sweep

Select `registry` on manual dispatch to measure 29 profiles from the
[ICC Profile Registry](https://registry.color.org/profile-registry/).
The job verifies each SHA-256 in `.github/ci/test-data/profile-registry.sha256`,
reuses the matching issue 987 fixture and downloads the remainder into a
temporary directory. Only reports and the manifest enter the artifact.
Characterization text is outside this profile set.

The job compares both float Lab rows for every profile with
`.github/ci/test-data/profile-registry-lab.tsv`. These four-decimal
regression values agreed locally and in run 51196511194. For VIGC 300 it
also checks both mean Delta E values (0.38 and 0.32) and the PRMG total
(198,318).

`registry/lab.tsv` holds the measured triples. `registry/results.tsv` holds
row counts, dump verdicts and PAWG outcomes. PAWG exit 1 requires a
completed report with failures. `registry/coverage/` contains cumulative
LLVM summaries for the objects exercised by the sweep and `totals.json`
across all objects. Registry gains stay outside combined totals and HTML.
Check mismatches are warnings. A download that is missing or does not match its
pinned SHA-256 is skipped with a warning and never run. The step fails only for
an invalid manifest entry or when no raw profiles were written; the job then
publishes offline measurements without partial registry data.

## Performance A/B (opt-in)

Coverage builds are Debug builds with atomic counters, so they cannot measure
throughput. Dispatch the workflow with `perf_ab` set to `true` to add a
separate `perf-ab` job; it does not run by default.

```bash
gh workflow run ci-code-coverage.yml --ref <branch> -f perf_ab=true
```

The job resolves the merge base with `master` and the head before installing
build dependencies. If the revisions are identical, it skips installation,
builds and comparison, and publishes the immutable hashes and explicit skip
reason in the summary and performance artifact. No revision performance
verdict is produced.

For distinct revisions, the job builds `iccBenchApply` and `iccFromXml` in
Release for each revision, using GCC, Clang, and Clang with
`ICCDEV_ENABLE_AVX2=ON`. `.github/scripts/perf-ab-compare.py` then runs both
builds on the 8, 9 and 15-output CLUTs, a matrix profile, a v4 LUT profile,
and an RGB-to-CMYK chain whose three-input LUT has four outputs. Rounds
interleave base and head and alternate which goes first to reduce ordering
effects. By default each build uses five timed repeats per case in each of
seven rounds, with 1048576 pixels and thread counts 1 and 4. The report records
these settings, each build's median Mpx/s and the median of the paired
head/base ratios. The two-sided sign test excludes ties and its p values are
unadjusted for multiple comparisons. Six wins and one tie give 6/6
(p = 0.03125). Six wins and one loss give 6/7 (p = 0.125).

A change strictly below 5% in the median paired ratio is labeled `under 5%`.
For changes of at least 5%, the report gives `faster` or `slower` when the
unadjusted p value is below 0.05 and `inconclusive` otherwise. These labels
are report-only timing screens.

Output checksums hash the raw float results, so they must be identical; a
difference is reported as a warning. Timing is report-only because hosted runners vary
20-30% between runs. Treat a hosted result as a screen, and confirm a claimed
gain on an idle machine with two build trees of the same compiler and flags:

```bash
python3 .github/scripts/perf-ab-compare.py --base out/base --head out/head --source . \
  --work "$(mktemp -d)" --label local --report report.md --csv ab.csv --threads 1,4
```

## Ubuntu 26.04 local reproduction

Use a fresh checkout on the native Linux filesystem for each measurement
to keep earlier raw profiles and reports separate. Select the revision to
measure before configuring CMake.

```bash
sudo apt-get update
sudo apt-get install -y clang-22 llvm-22 libclang-rt-22-dev binutils cmake gdb jq libxml2-utils ninja-build pkg-config libjpeg-dev libpng-dev libtiff-dev libxml2-dev libheif-dev nlohmann-json3-dev poppler-utils wget
checkout=$(mktemp -d "$HOME/iccdev-coverage.XXXXXXXX")
git clone https://github.com/InternationalColorConsortium/iccDEV.git "$checkout"
cd "$checkout"
git branch --show-current
git log -1 --oneline
cmake --preset linux-clang-coverage -S Build/Cmake -DCMAKE_C_COMPILER=clang-22 -DCMAKE_CXX_COMPILER=clang++-22 \
  -DICCDEV_ENABLE_TELEMETRY=ON
cmake --build out/linux-clang-coverage --parallel 32
mkdir -p coverage-report
ctest --test-dir out/linux-clang-coverage --no-tests=error -V --test-output-size-passed 65536 \
  --output-junit "$PWD/coverage-report/ctest-results.xml"
export GITHUB_WORKSPACE="$PWD"
export GIT_CONFIG_GLOBAL="$PWD/coverage-report/local.gitconfig"
export GITHUB_STEP_SUMMARY="$PWD/coverage-report/local-summary.md"
export DEBUGINFOD_URLS=
export SIMD_RESULT=skipped
```

From the repository root, execute the `run:` blocks of these steps from
`.github/workflows/ci-code-coverage.yml` in order in the same Bash session.
The environment above keeps the workflow's Git settings and Actions summary
local to this checkout.

1. **Exercise Testing CLI scripts for coverage** installs the tools, runs
   the scripts in a fresh copy of `Testing/` and writes `scripts/status.tsv`
   under `coverage-report/`.
   Set `export REGISTRY_RESULT=skipped` for offline runs. For the optional
   sweep, run **Exercise pinned ICC Registry profiles** next and set
   `export REGISTRY_RESULT=success` only if it completes successfully.
2. **Match raw profiles and report measured coverage** builds the profile
   lists and annotated HTML reports.
3. **Measure isolated SIMD paths for MPE CLUT interpolation** builds only
   `iccApplyNamedCmm` and its dependencies for each variant.
   Set `export SIMD_RESULT=success` after it succeeds, `failure` on failure
   or `skipped` if omitted.
4. **Publish measured coverage summary** reads the script statuses and
   writes `coverage-report/report.md`.

These commands reproduce the IccProfLib measurement and print the report.

```bash
llvm-profdata-22 merge -sparse --input-files=coverage-report/combined/IccProfLib2-inputs.txt -o coverage-report/combined/IccProfLib2.profdata
llvm-cov-22 report out/linux-clang-coverage/IccProfLib/libIccProfLib2d.so -instr-profile=coverage-report/combined/IccProfLib2.profdata IccProfLib
cat coverage-report/report.md
```

The merge command uses the input list generated by the matching step.
Do not merge every `.profraw` file into one profile: that produced mismatched
function data and changed the measured totals in local verification.

Add a script, CTest, or test file only as `docs/testing.md` allows.
For fixtures and changes to `CreateAllProfiles.sh`, `RunTests.sh` or
`RunBadTests.sh`, replay the workflow locally with and without the change.
Keep the binaries and CTest inputs fixed. Use fresh copies of `Testing/`
and separate raw profiles for each run. Compare combined covered counts
by library and executable. Prefer additions with a net gain. Maintainers may
also retain a focused check that protects a concrete specification or
interoperability requirement with no coverage gain. State the measured gain
and explain the behavior it protects.

For a directed CTest, replay this workflow with
the candidate excluded (`ctest -E`), then run the candidate alone after its
fixture setup tests (`ctest -R <name> -FA '.*'`). Count a fixture setup test
with the test that requires it. Merge each profile set by
ELF build ID as above, and compare covered lines, regions, branches, and
functions for the libraries and CLI executables. Use the result and the
specific correctness requirement when deciding whether to retain the test.
If a subset omits a library's only consumer, compare the individual objects
and count zero hits for that library with its full denominator unchanged.
Report a gain of zero when no additional lines, regions, branches or
functions execute. Judge correctness from the tool output and the asserted
result.

Issue #3245 provides a binary format example. ICC.2:2023 Table 124 requires
the float32 tint encoding word at element byte 12 to contain numeric zero.
The original defect wrote `fl32` even when `iccFromXml` reported success.
The focused CTest generates a profile with the real CLI and checks that word
in the output. It follows the profile's position tables to reach the tint
element. It does not assess calculator fidelity.

The measured header assertion added zero covered lines, regions, branches
or functions to the existing conversion examples. It is retained to detect
a recurrence of the incorrect binary encoding. Run the focused tests with

```bash
ctest --test-dir out/linux-clang-coverage -R '^iccdev[.]issue-3245-' -V
```

Issue #3258 checks relative and absolute paper white with two positive
`iccApplyToLink` conversions of the FOGRA39 profile. Each uses a 2-point
grid in four CMYK dimensions, placing unprinted paper at the first CLUT node.
The dependent checks read the generated `mAB` tag and compare its v4 Lab16
values with the ICC equations and the independent MATLAB calculation in the
[white-point example](../Tools/CmdLine/IccApplyNamedCmm/Readme.md).

Compared with the combined profiles from
<a href="https://github.com/InternationalColorConsortium/iccDEV/actions/runs/51704995866">run 51704995866</a>,
the pair adds 34 library lines, 6 functions, 9 branches and 21 regions.
The absolute conversion supplies this gain. The relative conversion guards
the D50 white and legacy Lab-to-v4 encoding with zero incremental coverage.
The pair retains the measured gain of the two replaced text-output commands
and checks the stored colour values.

```bash
ctest --test-dir out/linux-clang-coverage -R '^iccdev[.]issue-3258-' -V
```

Issue #3293 uses the same profile in reverse. Its `B2A2` saturation table
differs from `B2A0` and `B2A1`. The CTests check the dump, header intent 2,
Lab-to-CMYK endpoints and every 16-bit output in the 3-by-3-by-3 `A2B0`
DeviceLink CLUT. The reference scales v4 Lab by 65280/65535 for the v2
source, evaluates the input curves, tetrahedrally interpolates the
37-by-37-by-37 table, then evaluates the output curves. The tolerance
is one code per channel. These ink values are specific to FOGRA39.

```bash
ctest --test-dir out/linux-clang-coverage -R '^iccdev[.]issue-3293-' -V
```

Issue #3260 uses the FOGRA39 profile from #987. The fixture invokes
`iccApplyToLink` with relative colorimetric intent and BPC on both profiles.
The dependent check follows the tag table to the RGB-to-CMYK DeviceLink's
`A2B0` tag and reads its `mAB` CLUT. ICC.1:2022 sections 7.2 and 8.6
describe the header and DeviceLink tags. Section 10.12, Tables 45 and 46,
defines the CLUT offset, grid, precision and sample order.

For this 3-by-3-by-3 grid, blue varies fastest. Nodes 2, 13 and 18 correspond
to blue, mid-gray and red. The check allows one 16-bit code per channel
around the [measured CMYK values](../Tools/CmdLine/IccApplyNamedCmm/Readme.md).
ICC.1 specifies how these samples are stored. The ink values depend on the
profiles and CMM.

```bash
ctest --test-dir out/linux-clang-coverage -R '^iccdev[.]issue-3260-' -V
```

For issue #987, compare the CTest's eager read with a separate validation
using the installed tools on `PATH`:

```bash
profile=Testing/Issues/987/Coated_Fogra39L_VIGC_300.icc
iccDumpProfile --read --diag 1 "$profile"
iccDumpProfile -v "$profile"
```

The first command reads all 14 tags without validation. It exits 0 on this
profile and 1 on a parse failure (#2453). The CTest also rejects the text
`Unable to parse` and `1936077618` (the `chad` tag type `sf32` misread as a size).
The second command exits 0 with one warning about nonzero vendor-specific
profile flags. With `-v`, a parse failure is a critical validation error:
the tool returns `-1` (Linux shell status `255`).

The issue #2385 CTests only exercise the changed TIFF writers; their commands
also pass without the fix. Judge the fix from `iccTiffDump` output:

```bash
out=$(mktemp -d)
iccFromXml Testing/SpecRef/SixChanInputRef.xml "$out/six.icc"
iccApplyProfiles Testing/mcs/CMYKSS-Numbered-Overprint.tif "$out/spectral-36.tif" 0 0 0 0 1 "$out/six.icc" 1
iccTiffDump "$out/spectral-36.tif"
iccFromXml Testing/V2/v2RgbLut8.xml "$out/lut.icc"
iccProfileVisualize "$out/lut.icc"
iccTiffDump "$out/lut_A2B0.tif"
```

The fixed spectral dump prints `ExtraSamples:      35 entries (tag 338)` and
`ExtraSamples type codes: 0 (Unspecified) x 35`. Before the fix it printed
`ExtraSamples:      not stored; libtiff treats 35 of 36 samples as non-color`.
Neither fixed dump prints a `TIFF diagnostics:` line. Before the fix both
counted one libtiff warning; the visualizer TIFF drew
`Unknown field with tag 317 (0x13d)`. `iccTiffDump` exits 0 in both cases.
