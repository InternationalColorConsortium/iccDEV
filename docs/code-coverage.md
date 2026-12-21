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
The CLI table gives covered and total lines so the denominator is explicit.
The Actions summary and evidence artifact contain measured percentages, the
JUnit result, tool logs, profile maps, and text reports. Download the separate
`iccdev-code-coverage-html` artifact and open `index.html` to browse annotated
source coverage. The evidence artifact omits the duplicate HTML tree. A script's
exit status and coverage show execution; they do not establish tool correctness.
Judge a defect with the affected command line tool's raw output and exit status,
without script code assigning a separate verdict.

`RunTests.sh` also exercises `iccApplyToLink` and `iccFromCube` after profile
creation. The report includes their source coverage and each Testing script's
exit status. The MCS preview scripts may return a nonzero status under issue
#2379; their logs and warning statuses remain in the artifact.

`RunBadTests.sh` runs the selected malformed inputs in `Testing/BadTests/`.
Each CLI invocation prints its raw output and exact exit status, and the script
stops if a status changes. Its log and measured coverage are included in the
combined report.

## Ubuntu 26.04 local reproduction

Run these commands in the native Linux filesystem. They select the same Clang
version, shared-library preset, CTests, and `Testing/` entry points as CI.

```bash
sudo apt-get update
sudo apt-get install -y clang-22 llvm-22 libclang-rt-22-dev binutils cmake jq libxml2-utils ninja-build libjpeg-dev libpng-dev libtiff-dev libxml2-dev libheif-dev nlohmann-json3-dev
git clone https://github.com/InternationalColorConsortium/iccDEV.git
cd iccDEV
git branch --show-current
git log -1 --oneline
cmake --preset linux-clang-coverage -S Build/Cmake -DCMAKE_C_COMPILER=clang-22 -DCMAKE_CXX_COMPILER=clang++-22
cmake --build out/linux-clang-coverage --parallel 32
mkdir -p coverage-report
ctest --test-dir out/linux-clang-coverage --no-tests=error -V --output-junit "$PWD/coverage-report/ctest-results.xml"
cmake --install out/linux-clang-coverage --prefix "$PWD/out/coverage-install"
cp -a Testing out/coverage-testing
mkdir -p out/linux-clang-coverage/coverage-raw/scripts
export PATH="$PWD/out/coverage-install/bin:$PATH"
export LLVM_PROFILE_FILE="$PWD/out/linux-clang-coverage/coverage-raw/scripts/%p-%m.profraw"
iccHeifDump .github/ci/test-data/heif/valid-prof.heic
(cd out/coverage-testing && ./CreateAllProfiles.sh)
(cd out/coverage-testing && ./RunTests.sh)
(cd out/coverage-testing && ./RunBadTests.sh)
(cd out/coverage-testing/HDR && ./mkprofiles.sh)
(cd out/coverage-testing/Display && ./RunProtoTests.sh)
(cd out/coverage-testing/hybrid && ./BuildAndTest.sh)
(cd out/coverage-testing/CalcTest && ./checkInvalidProfiles.sh)
(cd out/coverage-testing/mcs && ./updateprev.sh)
(cd out/coverage-testing/mcs && ./updateprevWithBkgd.sh)
```

The workflow's **Match raw profiles and report measured coverage** and
**Publish measured coverage summary** steps contain the direct report commands.
Run those blocks from the repository root to generate `coverage-report/report.md`.
Before copying them to a local shell, set the two output paths below. The first
keeps the workflow's credential setting in a scratch Git config; the second
holds the local copy of the Actions summary. Ubuntu's `debuginfod` lookup is
disabled for the local report because this build already contains its symbols.

```bash
export GIT_CONFIG_GLOBAL="$PWD/coverage-report/local.gitconfig"
export GITHUB_STEP_SUMMARY="$PWD/coverage-report/local-summary.md"
export DEBUGINFOD_URLS=
llvm-profdata-22 merge -sparse --input-files=coverage-report/combined/IccProfLib2-inputs.txt -o coverage-report/combined/IccProfLib2.profdata
llvm-cov-22 report out/linux-clang-coverage/IccProfLib/libIccProfLib2d.so -instr-profile=coverage-report/combined/IccProfLib2.profdata IccProfLib
cat coverage-report/report.md
```

The merge command uses the input list generated by the matching step.
Do not merge every `.profraw` file into one profile: that produced mismatched
function data and changed the measured totals in local verification.

Do not add another script, CTest, or test file without explicit maintainer
direction. Reuse the existing workflow, runner, and tracked inputs. A new
RunTests.sh check must invoke the real tool on one line with literal CLI
arguments. Do not use shell substitution, pipes, redirection, wrappers, or
exit-status handling that can mask, obscure, or underreport defects. Do not
treat a generated file's existence or a coverage percentage as a semantic pass.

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
