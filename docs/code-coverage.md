# Code coverage

`ci-code-coverage.yml` builds the selected ICC command line tools with Clang
coverage instrumentation and runs the registered direct CLI CTests with
`ctest -V`. Each CTest names the actual target binary and its literal arguments
in `Build/Cmake/Testing/ToolCoverage.cmake` or an issue-specific CMake file.
The verbose job log contains each tool's output and process status.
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
and script exit statuses. The evidence artifact also contains tool logs,
profile maps, detailed QA results and text reports. Download the separate
`iccdev-code-coverage-html` artifact and open `index.html` to browse annotated
source coverage. The evidence artifact omits the duplicate HTML tree. A script's
exit status and coverage show execution; they do not establish tool correctness.
Judge a defect with the affected command line tool's raw output and exit status,
without script code assigning a separate verdict.

`RunTests.sh` also exercises `iccApplyToLink` and `iccFromCube` after profile
creation. Each Testing script, including both MCS preview scripts, must
succeed. On failure the job stops and the evidence artifact retains the log
and the failing script's exit status in `coverage-report/scripts/status.tsv`.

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

For #3096 and #3231, `scripts/Cube/` holds the generated tables, aRGB
profiles and JSON, and exported links. The replay checks both interpolation
modes at all 125 pairwise grid points, the three imported precision-zero
domain curves, V4 xCLR links with their required colorant tables, V5 links
without legacy tables and all 4,913 aRGB triplets after a JSON round trip.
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

For #3227, `scripts/apply-summary.md` reports column alignment, profile
requests and sample comparisons. The evidence includes Search and Silver
replay JSON, both hybrid JSON and text pairs, and `ReverseBands.icc`.
The hybrid check compares 72 reflectances at four decimals and allows
0.01 percentage point of CMYK round-trip error. Silver checks 36 shared
wavelengths on the 401-channel grid. Reversed device channels must omit
the ascending wavelength label. Replay the checks from the repository root
with `python3 .github/scripts/check-apply-coverage.py coverage-report/scripts`.

Separate AVX2 and AVX-512 builds replay the same ICC bytes. Check
`scripts/avx2/` and `scripts/avx512/` for dispatch counters and annotated
source in `interpolation.txt`. Each tetrahedral calculation writes 15
channels. Only linear mode uses SIMD. The report names the actual kernel
on the runner and excludes these profiles from the baseline totals.

`RunBadTests.sh` runs the selected malformed inputs in `Testing/BadTests/`.
Each CLI invocation prints its raw output and exact exit status, and the script
stops if a status changes. The workflow also checks that `iccToXml` rejected
the malformed named-color profile while reading it. A missing file produces
the same exit status.

## Ubuntu 26.04 local reproduction

Use a fresh checkout on the native Linux filesystem for each measurement
to keep earlier raw profiles and reports separate. Select the revision to
measure before configuring CMake.

```bash
sudo apt-get update
sudo apt-get install -y clang-22 llvm-22 libclang-rt-22-dev binutils cmake jq libxml2-utils ninja-build libjpeg-dev libpng-dev libtiff-dev libxml2-dev libheif-dev nlohmann-json3-dev
checkout=$(mktemp -d "$HOME/iccdev-coverage.XXXXXXXX")
git clone https://github.com/InternationalColorConsortium/iccDEV.git "$checkout"
cd "$checkout"
git branch --show-current
git log -1 --oneline
cmake --preset linux-clang-coverage -S Build/Cmake -DCMAKE_C_COMPILER=clang-22 -DCMAKE_CXX_COMPILER=clang++-22
cmake --build out/linux-clang-coverage --parallel 32
mkdir -p coverage-report
ctest --test-dir out/linux-clang-coverage --no-tests=error -V --output-junit "$PWD/coverage-report/ctest-results.xml"
export GITHUB_WORKSPACE="$PWD"
export GIT_CONFIG_GLOBAL="$PWD/coverage-report/local.gitconfig"
export GITHUB_STEP_SUMMARY="$PWD/coverage-report/local-summary.md"
export DEBUGINFOD_URLS=
```

From the repository root, execute the `run:` blocks of these steps from
`.github/workflows/ci-code-coverage.yml` in order in the same Bash session.
The environment above keeps the workflow's Git settings and Actions summary
local to this checkout.

1. **Exercise Testing CLI scripts for coverage** installs the tools, runs
   the scripts in a fresh copy of `Testing/` and writes `scripts/status.tsv`
   under `coverage-report/`.
2. **Match raw profiles and report measured coverage** builds the profile
   lists and annotated HTML reports.
3. **Measure isolated SIMD paths for MPE CLUT interpolation** builds only
   `iccApplyNamedCmm` and its dependencies for each variant.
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
by library and executable and retain only changes with a net gain.

For a directed CTest, replay this workflow with
the candidate excluded (`ctest -E`), then run the candidate alone after its
fixture setup tests (`ctest -R <name> -FA '.*'`). Count a fixture setup test
with the test that requires it. Merge each profile set by
ELF build ID as above, and compare covered lines, regions, branches, and
functions for the libraries and CLI executables. Remove a CTest that adds no
covered lines, regions, branches, or functions to the combined CTest and
Testing-script result. A generated file's existence or a coverage percentage
is not a semantic pass.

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
