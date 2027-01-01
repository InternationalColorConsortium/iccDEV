# Code coverage

The `ci-code-coverage` workflow builds the iccDEV libraries and command line
tools with Clang source-based coverage, runs the CTest suite and the scripts in
`Testing/`, and publishes a report of which code ran: percentages for each
library and tool, plus annotated source you can browse.

Coverage shows that code executed. It does not show that the output was
correct. Check a tool's output and exit status for that.

## Run the workflow

The workflow runs only on request. In GitHub, open **Actions**, choose
**ci-code-coverage**, select **Run workflow** and pick a branch. From a
terminal:

```bash
gh workflow run ci-code-coverage.yml --ref <branch>
```

## Read the results

Open the finished run and read its **Summary** page. It has two tables:

| Table | What it covers |
|---|---|
| CTests | The four libraries, measured with the CTest suite alone. |
| CTests and Testing scripts | The libraries again, plus every command line tool, after the scripts in `Testing/` also ran. |

Each row gives the percentage of regions, functions, lines and branches that
ran. The covered/total line count next to it shows how much code that is.
**All libraries** adds the four libraries together. The line above the tables
names the commit and says whether the CTest and Testing-script steps
succeeded. A failed step is a warning, not a failure of the run: the report
covers whatever ran. A library or tool that no test ran is different: the
summary then starts with **Incomplete report** and the report step fails.

- **Function**: a function that ran at least once.
- **Line**: a source line with code that ran.
- **Region**: a block of code that runs as a unit, such as a loop body or one
  arm of an `if`.
- **Branch**: one outcome of a condition, for example true or false.

The run also has two artifacts. They expire, so download what you need.

| Artifact | Contents |
|---|---|
| `iccdev-code-coverage-html` | Unzip it and open `index.html`. Each library and tool has annotated source that shows how often every line ran and highlights the lines that never did. |
| `iccdev-code-coverage-report` | `report.md` (the summary tables), `text/` (one `llvm-cov report` per library and tool, with per-file numbers) and `logs/` (the CTest output and the output of each Testing script). |

## What is measured

- **Libraries**: `IccProfLib`, `IccXML`, `IccJSON` and `IccConnect`. Each is
  reported on its own source directory, so the library rows do not overlap.
- **Tools**: every command line tool, reported on its own source (`Tools/`,
  `IccXML/CmdLine` and `IccJSON/CmdLine`). Tools appear only in the second
  table.
- **CTests**: `ctest` on the instrumented build.
- **Testing scripts**: the scripts in `Testing/`, run from a copy so the
  checkout stays clean, and four optional groups of `RunTests.sh`
  (`--coverage-formats`, `--coverage-apply`, `--coverage-plots` and
  `--coverage-carriers`), each limited to two minutes. The **Run Testing
  scripts** step in the workflow lists them.

## Reproduce it locally

Use Linux with Clang 22. If your Ubuntu release does not package LLVM 22, add
the apt.llvm.org repository first. The LLVM tools must match the compiler
version.

```bash
sudo apt-get install -y clang-22 llvm-22 libclang-rt-22-dev binutils cmake \
  ninja-build pkg-config libjpeg-dev libpng-dev libtiff-dev libxml2-dev \
  libheif-dev nlohmann-json3-dev
cmake --preset linux-clang-coverage -S Build/Cmake \
  -DCMAKE_C_COMPILER=clang-22 -DCMAKE_CXX_COMPILER=clang++-22 \
  -DICCDEV_ENABLE_TELEMETRY=ON
cmake --build out/linux-clang-coverage --parallel 4
ctest --test-dir out/linux-clang-coverage --no-tests=error --output-on-failure
```

Every instrumented binary, whether an executable or a shared library, writes
its own raw profile (`.profraw`). CTest profiles go to
`out/linux-clang-coverage/coverage-raw/`. To add the Testing scripts, run them
from a copy of `Testing/` with the installed tools on `PATH` and a profile
directory of your own:

```bash
cmake --install out/linux-clang-coverage --prefix "$PWD/out/coverage-install"
mkdir -p out/coverage-testing out/linux-clang-coverage/coverage-raw/scripts
cp -a Testing/. out/coverage-testing/
cp .github/ci/test-data/heif/valid-prof.heic out/coverage-testing/CLI/
export PATH="$PWD/out/coverage-install/bin:$PATH"
export LLVM_PROFILE_FILE="$PWD/out/linux-clang-coverage/coverage-raw/scripts/%p-%m.profraw"
(cd out/coverage-testing && ./CreateAllProfiles.sh && ./RunTests.sh)
```

Report one library by merging only the raw profiles that belong to it. For a
tool, use its executable, for example
`out/linux-clang-coverage/Tools/IccApplyProfiles/iccApplyProfiles`, and list
`Tools IccXML/CmdLine IccJSON/CmdLine` in place of `IccProfLib`.

```bash
build=out/linux-clang-coverage
lib=$build/IccProfLib/libIccProfLib2d.so
mkdir -p out/coverage-local
id=$(readelf -n "$lib" | awk '/Build ID:/ {print $3; exit}')
for profile in "$build"/coverage-raw/*.profraw "$build"/coverage-raw/scripts/*.profraw; do
  profile_id=$(llvm-profdata-22 show --binary-ids "$profile" |
    awk '/^Binary IDs:/ {getline; print $1; exit}')
  [ "$profile_id" = "$id" ] && echo "$profile"
done > out/coverage-local/profiles.list
llvm-profdata-22 merge -sparse --input-files=out/coverage-local/profiles.list \
  -o out/coverage-local/lib.profdata
llvm-cov-22 report "$lib" -instr-profile=out/coverage-local/lib.profdata IccProfLib
llvm-cov-22 show "$lib" -instr-profile=out/coverage-local/lib.profdata \
  -format=html -output-dir=out/coverage-local/html IccProfLib
```

### Why each binary is merged on its own

Merging every raw profile into one file gives wrong totals. In a local
comparison it made `llvm-cov` print `warning: N functions have mismatched
data` and report fewer functions and lines for `libIccProfLib2d.so` than the
per-binary merge. The workflow therefore matches each raw profile to the
binary that wrote it, by the ELF build ID that `llvm-profdata show
--binary-ids` reads from the profile and `readelf -n` reads from the binary,
and merges the profiles of each binary separately.

## Measure the effect of a change

When you add or change a fixture, a `Testing/` script or a CTest, measure
coverage with and without the change on the same binaries:

1. Build once and keep the binaries and CTest inputs fixed.
2. Run the suite without the change, move `coverage-raw` aside, then run it
   with the change. Use a fresh copy of `Testing/` for each run.
3. Merge each run per binary, as above, and compare the covered and total
   counts of lines, regions, branches and functions for each library and tool.
   Compare counts, not percentages: a rounded percentage can hide a
   one-branch change.

For one CTest, compare a run with the test excluded (`ctest -E <name>`) against
a run with it. CTest also runs the fixture setup tests that the selected test
requires; count them with the test.

Prefer changes that add coverage. A focused check that protects a concrete ICC
specification or interoperability requirement may be kept with no gain. State
the measured gain, even when it is zero, and the behavior the check protects.

## Notes and troubleshooting

- The coverage preset is a Debug build without sanitizers. Instrumentation
  uses atomic counters so multi-threaded tools report consistent counts.
- `ICCDEV_ENABLE_TELEMETRY=ON` compiles in the timing code of the Apply tools.
  It changes the number of compiled lines, so compare runs that use the same
  setting.
- Raw profiles from an earlier build do not match a rebuilt binary. Delete
  `coverage-raw` after you rebuild.
- `Testing/RunBadTests.sh` feeds deliberately malformed profiles to the tools.
  Rejections there are expected.

| Message or symptom | Cause |
|---|---|
| `Incomplete report, missing profiles: <name>/<phase>` fails the report step | No raw profile matched that library or tool in the `ctest` or `combined` table. No test or script ran it, or it was rebuilt after its profiles were written. Check that the build and test steps ran and that nothing rebuilt the binaries afterwards. |
| `functions have mismatched data` from `llvm-cov` | Profiles from different binaries or builds were merged together. Merge per binary. |
| A step has a warning but the run is green | A CTest or Testing script failed. Read its log in `logs/`. |
