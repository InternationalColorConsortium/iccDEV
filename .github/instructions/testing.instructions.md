---
applyTo: "Testing/**"
---

# Testing Instructions

Choose fixtures and checks for the changed behavior. See `docs/testing.md`
for interpreting results and `Testing/README.md` for script prerequisites.

## Test Infrastructure

| Script | Purpose | Prerequisite |
|--------|---------|--------------|
| `Testing/CreateAllProfiles.sh` | Generate ICC/iccMAX profiles from XML | `iccFromXml` on PATH |
| `Testing/RunTests.sh` | Validate profiles with round-trip and CMM apply | tools on PATH |
| `Testing/CreateAllProfiles.bat` | Windows equivalent | tools on PATH |
| `Testing/RunTests.bat` | Windows equivalent | tools on PATH |

`CreateAllProfiles.sh` and `RunTests.sh` auto-source `Testing/path.sh` when it
is present. Source checkouts do not generate that file during an ordinary
CMake build; release staging may provide it. For an out-of-tree developer
build, set `PATH` explicitly and verify the selected executable before changing
into `Testing`.

For Linux sanitizer builds, run the applicable build first, then use an
absolute build directory. This TSan example remains valid in every nested
Testing directory:

```bash
ICCDEV_TSAN_BUILD="$(realpath out/linux-clang-tsan)"
test -x "$ICCDEV_TSAN_BUILD/Tools/IccApplyProfiles/iccApplyProfiles"
ICCDEV_TSAN_TOOL_PATH="$(find "$ICCDEV_TSAN_BUILD/Tools" -mindepth 1 -maxdepth 1 -type d -print | paste -sd: -)"
test -n "$ICCDEV_TSAN_TOOL_PATH"
export PATH="$ICCDEV_TSAN_TOOL_PATH:$PATH"
cd Testing
test "$(readlink -f "$(command -v iccApplyProfiles)")" = "$ICCDEV_TSAN_BUILD/Tools/IccApplyProfiles/iccApplyProfiles"
```

Use `out/linux-clang-asan` plus `iccDumpProfile`, or
`out/linux-clang-msan` plus `iccFromXml`, for the corresponding lane. Do not
construct a tool path from the current Testing directory or an unmatched
`Tools/*` glob: those forms can silently select no executable or a different
checkout. Check each command's exit status and diagnostics. Some legacy
wrappers can return 0 after a child reports a failure.

## CTest Gate

The standard local and CI entry point for tool testing is CTest, configured from
`Build/Cmake/Testing/CMakeLists.txt`. Build with `ENABLE_TESTS=ON` and
`ENABLE_TOOLS=ON`, then run:

```bash
ctest --test-dir build -N --no-tests=error
ctest --test-dir build --output-on-failure --no-tests=error
cmake --build build --target check
```

For Visual Studio generators, pass the configuration:

```cmd
ctest --test-dir out/vs2022-x64 -C Release -N --no-tests=error
ctest --test-dir out/vs2022-x64 -C Release --output-on-failure --no-tests=error
cmake --build out/vs2022-x64 --config Release --target check
```

Windows test registration depends on the targets in the selected build.
The batch wrapper runs scripts in a disposable copy of `Testing/` under
the build tree to protect source fixtures.

Use `.github/scripts/iccdev-windows-clut-avx2-benchmark.ps1` with
separate baseline and AVX2 Release build directories. The helper alternates
execution order, covers output counts 8-16, and verifies bit-exact output
parity for every lane.

Windows CTest wrappers source runtime DLL directories from `CMakeCache.txt`
through `Build/Cmake/Testing/WindowsRuntimePaths.cmake`. Keep that helper in
sync when adding Windows tests that execute build-tree tools, especially for
vcpkg DLLs, MSVC Debug CRT DLLs, and MinGW runtime DLLs such as
`libwinpthread-1.dll`. MinGW compiler builds still require the UCRT64 `bin`
directory on the invoking shell `PATH`.
The Windows wrapper builds a bounded runtime `PATH` for tool execution instead
of inheriting an unbounded developer environment.

See `docs/ctest.md` for the curated suite catalog, fixtures, and add-test
process. Use `ctest --test-dir <build> -N --no-tests=error` as the authoritative
list for the selected platform and build options; do not hard-code a global
suite count.

CTest registration and workflow count assertions are maintainer-owned. General
contributors should not edit `Build/Cmake/Testing/` or `.github/workflows/**`
unless a maintainer explicitly requests that change.

## Regression Tests

PoC profiles for automated regression testing live in `.github/ci/regression/`.
Use `.github/ci/regression/README.md` as the canonical catalog and naming guide.

Exercise the JSON profile reader with the tracked metadata fixture.

```bash
Build/Tools/IccFromJson/iccFromJson Testing/Format/metadata-numeric-coverage.json /tmp/metadata-numeric-json.icc
Build/Tools/IccDumpProfile/iccDumpProfile /tmp/metadata-numeric-json.icc ufix
```

For the CIE 1931 observer and the English (US) profile description in
`Testing/Display/sRGB_D65_MAT.xml`, use the direct `iccFromXml` and
`iccDumpProfile` commands in `.github/skills/json-config-regression/SKILL.md`.
For `mluc` text, see [Localized Unicode text](../../Testing/README.md#localized-unicode-text).

Run the tracked IT8 and TIFF configurations directly with `iccApplyNamedCmm -cfg`
and `iccApplyProfiles -cfg` as shown in [JSON command-line configurations](../../Testing/README.md#json-command-line-configurations).

Script-based gates live in `.github/scripts/`, including:

- `iccdev-pcc-zero-illuminant-regression-tests.sh`
- `iccdev-calculator-regression-tests.sh`
- `iccdev-lut16-zero-curve-regression-tests.sh`
- `iccdev-namedcolor-apply-regression-tests.sh`
- `iccdev-v5-namedcmm-regression-tests.sh`
- `iccdev-version-bcd-regression-tests.sh`
- `iccdev-profile-visualize-tests.sh`

When adding a new regression input, add the matching script or workflow assertion
in the same change.

## Test Profile Directories

See the [profile directory reference](../../Testing/README.md#profile-directory-reference)
for example files and the [round-trip classification](../../Testing/README.md#ci-round-trip-classification)
for expected outcomes.

## Adding a New Test Profile

1. Check the nearest existing fixture for the expected formats and verdict.
2. Add generation steps to `CreateAllProfiles.sh` and `CreateAllProfiles.bat`
   for profiles the scripts should build. Keep deliberate validation
   failures in the corresponding negative checks.
3. When changing script coverage, keep `RunTests.sh` and `RunTests.bat`
   aligned. Check both the reported reason and any expected output file.
4. Add regression PoCs under `.github/ci/regression/` only when they should run
   in automated CI.
5. If the profile affects automated coverage, update any scoped fixture or
   generated-profile count owned by `Build/Cmake/Testing/CMakeLists.txt` and
   its direct consumers. Do not add a global CTest count: registration varies
   by platform and build options. For WASM profile parity, also update
   `Build/Cmake/wasm-package/regression.js`; workflow inputs alone do not
   change the packaged fallback count.

## Maintainer CTest Suite Changes

This process is for iccDEV maintainers. General contributors should describe
the needed automated coverage in the issue or pull request instead of editing
CTest or workflow infrastructure directly.

1. Add the focused script under `.github/scripts/` or extend the existing
   `Testing/*.sh` and `Testing/*.bat` scripts.
2. Register the test in `Build/Cmake/Testing/CMakeLists.txt`.
3. Use `FIXTURES_REQUIRED iccdev_profiles` when the test needs generated
   profiles.
4. Update `docs/ctest.md` with the test name, source script, labels, and any
   scoped fixture-count changes. Discover the suite total instead of recording
   it as a durable expectation.

## Validation Output

Read the full `Validation Report` from `iccDumpProfile -v`. Warnings and
non-compliance can both return zero. The manifest in
`Testing/qa-profile-manifest.tsv` records verdicts and exits separately.

## JSON and Python Testing

For XML and JSON round trips, compare the returned ICC bytes separately
from any document changes. Check the expected profile ID handling for
the chosen save options. See
[Authored XML and JSON fixtures](../../Testing/README.md#authored-xml-and-json-fixtures)
and `.github/skills/python-bindings-test/SKILL.md`.
