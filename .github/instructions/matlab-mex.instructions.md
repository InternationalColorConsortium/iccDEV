---
applyTo: "matlab/**"
---

# MATLAB/Octave MEX Bindings -- Path-Specific Instructions

## What This Is

MATLAB/Octave interface to IccProfLib via a single MEX gateway binary.
An OOP wrapper layer in the `+iccdev` package namespace provides
MATLAB-idiomatic classes on top of the MEX function calls.

For Copilot review criteria, use the concise companion file
`matlab-code-review.instructions.md`; keep implementation conventions here.

## File Structure

```
matlab/
  mex/
    icc_mex.cpp           # MEX gateway (702 lines) -- action-string dispatch
  +iccdev/
    +qa/
      check_luminance_normalization.m  # Issue #1811 fixture calculation model
      check_colorimetry_issue_1475.m   # Issue #1475 D50 table comparison
      audit_pawg_q1.m          # PAWG Q1 metric calculation/native comparison
      bounded_grid.m           # Sample-budgeted device grid construction
      delta_e_2000.m           # Independently tested CIEDE2000 calculation
      pcs_to_lab.m             # Lab/XYZ internal PCS decoding
      path_entries.m         # Safe PATH splitting without current-dir entries
      path_contains.m        # Platform-aware PATH entry comparison
    IccProfile.m          # Profile class (open, read, header, color_space)
    IccCmm.m              # Color management module wrapper
    IccApply.m            # Thread-safe per-thread apply handle
    plot.m                # Render graphs from the iccProfilePlot data model
    ColorSpace.m          # Color space signature enum
    RenderingIntent.m     # Rendering intent enum
    Interpolation.m       # Interpolation method enum
    sig_to_str.m          # Signature to string utility
  examples/
    read_profile.m        # Profile reading example
    color_transform.m     # Color transform example
    ciede2000.m            # Single- and multiple-pair CIEDE2000 example
    luminance_normalization.m # Explain issue #1811 fixture scaling
    colorimetry_issue_1475.m  # Explain issue #1475 D50 reduction differences
    gamma_curve.m         # curveType u8Fixed8 gamma calculation example
    spectral_tiff_assurance.m # Optional spectral TIFF round-trip checks
    spectral_viewer.m      # Optional R2025a+ manual viewer
  build_mex.m             # Build script (auto-detects library location)
  run_gamma_qa.m          # Issue #815 gamma fixture and math verification
  add_docker_path.m       # Opt-in current-process Docker PATH helper
  tests/
    test_iccdev.m         # Test suite (MATLAB/Octave compatible)
    test_luminance_normalization.m # Dependency-free issue #1811 check
    test_colorimetry_issue_1475.m  # Dependency-free issue #1475 check
    test_pawg_q1.m             # MATLAB/native PAWG Q1 agreement
    test_delta_e_2000.m        # CIEDE2000 single/batch reference examples
    test_usage_guidance.m      # Actionable missing-argument usage examples
    fixtures/default_usage_examples.txt # Expected identifiers and commands
  README.md               # Usage documentation
```

## Architecture

### MEX Gateway Pattern

`icc_mex.cpp` uses a single-entry-point design with action-string dispatch:

```matlab
result = icc_mex('action_name', arg1, arg2, ...);
```

Actions include: `profile_open`, `profile_read`, `profile_header`, `profile_free`,
`cmm_create`, `cmm_attach`, `cmm_begin`, `cmm_info`, `cmm_apply`, `cmm_free`,
`apply_create`, `apply_apply`, `apply_free`.

### Handle Registry

A global handle table maps integer handles to C++ object pointers:
- `profile_open` returns a handle (integer)
- Subsequent calls pass the handle to identify the object
- `profile_free` releases the handle and deletes the C++ object
- Prevents dangling pointers across MATLAB/Octave workspace operations

### OOP Layer

The `+iccdev` package provides MATLAB classes that wrap MEX calls:

```matlab
repo_root = fileparts(fileparts(which('build_mex')));
profile_path = fullfile(repo_root, 'Testing', ...
  'sRGB_v4_ICC_preference.icc');
prof = iccdev.IccProfile(profile_path);
hdr = prof.header();
disp(hdr.versionString);
prof.close();

cmm = iccdev.IccCmm();
cmm.attach(profile_path);
cmm.attach(profile_path);
cmm.begin();
out = cmm.apply([0.5, 0.3, 0.1]);
cmm.close();
```

## Build

`docs/matlab-bindings.md` is the canonical user workflow, including portable
Windows PowerShell discovery for the checkout, MATLAB, Visual Studio, and
vcpkg. The Windows build root is `repo\msvc`. Do not publish machine-specific
absolute paths in examples. Use PowerShell for Windows commands, MATLAB
`setenv` for current-process environment changes, and reserve shell `export`
for explicitly labelled Unix-shell blocks.

### MATLAB

```matlab
cd matlab
build_mex
```

On Windows, the canonical local build root is `repo\msvc`; set
`ICCDEV_BUILD_DIR` from PowerShell or use MATLAB `setenv` before `build_mex`.
Do not present shell `export` as MATLAB or Windows syntax.
When investigating a test failure with an existing MEX, first record the exact
failed command and first error, check the selected build directory, Java,
private MEX, and required native tools, then rerun the affected entry point.
Rebuild when an artifact is absent or stale, or relevant source changed. A
long `PATH` alone does not prove that MATLAB failed to find `cl`.

`build_mex.m` searches for `IccProfLib2-static` in these directories
(relative to its selected build root; when run from `matlab/`, the fallback
build root is `../Build`):
1. `ICCDEV_BUILD_DIR` environment variable (if set)
2. `../Build/` (fallback CMake build dir)
3. `../Build/IccProfLib/`
4. `../Build/lib/`
5. `../Build/Release/` and `../Build/Debug/`
6. `../Build/IccProfLib/Release/` and `../Build/IccProfLib/Debug/`

### Octave

```bash
cd matlab && octave --eval "build_mex"
```

## Test

Run from the repository root so both the package namespace and tests are on
the MATLAB/Octave path:

```matlab
addpath('matlab');
addpath('matlab/tests');
test_iccdev();
```

Or from Octave at the repository root:
```bash
octave --eval "addpath('matlab'); addpath('matlab/tests'); test_iccdev();"
```

For the extended local smoke and stress checks:

```matlab
addpath('matlab');
run_local_qa();
test_add_docker_path();
test_plot();
```

`run_local_qa` includes `test_iccdev`, PAWG Q1, and the gamma fixture check.

For optional spectral TIFF assurance, run the examples separately from
`run_ci_qa`. First set `ICCDEV_BUILD_DIR` to a Release build of this checkout
containing `iccTiffDump` and an `iccSpecSepToTiff` whose `--help` lists
`--split`. A tool from an earlier revision in another build tree can pass
ordinary MATLAB QA while failing the split assurance script:

```matlab
repo_root = fileparts(fileparts(which('build_mex')));
run(fullfile(repo_root, 'matlab', 'examples', 'spectral_tiff_assurance.m'));
```

`spectral_viewer.m` is a manual R2025a+ desktop example requiring the
Hyperspectral Imaging Library add-on. It is outside `run_ci_qa`. Its supplied
wavelength vector and false-color display do not establish TIFF wavelength
metadata or an ICC color transform. The source MetaCow image has a visible
attribution footer in its pixels; retain that attribution when displaying it.

Public constructors and functions that require arguments must reject a bare
invocation with a stable `iccdev:*Required` identifier and a working example.
Keep `test_usage_guidance.m` and its fixture synchronized when adding or
renaming a public entry point. Shape-validation errors must state how rows map
to results and provide copy/paste-ready single-item and batch examples. Show
interactive UI defaults before automation-only hidden or headless variants.

For MATLAB-only workflow or documentation iteration, use
`.github/scripts/preflight-safety-checks.sh --fast-lane=matlab` and the focused
MATLAB tests. Do not run unrelated broad CTest suites unless native CTest
behavior is part of the change.

For Docker CLI interoperability:

```matlab
run_docker_qa();
```

For issue #1811 luminance calculations, first run the dependency-free MATLAB
model:

```matlab
test_luminance_normalization();
run('matlab/examples/luminance_normalization.m');
```

Then run the native C++ implementation check from a CMake tree configured with
`ENABLE_TESTS=ON`:

```powershell
$NativeBuildArgs = @(
  '--build', $Build
  '--config', 'Release'
  '--target', 'iccLuminanceNormalizationTest'
)
& $CmakeExe @NativeBuildArgs

$NativeTestArgs = @(
  '--test-dir', $Build
  '-C', 'Release'
  '-R', '^iccdev\.luminance-normalization$'
  '--output-on-failure'
  '--no-tests=error'
)
& $CtestExe @NativeTestArgs
```

The MATLAB layer validates XML fixture scaling and emulates `icFloatNumber`
precision. The native CTest calls `CIccInfo::CheckLuminance` and pins its
warning status, message, nominal `0.99`/`1.01` endpoints, adjacent float
values, and physical Y values 5, 300, and 500.

The rolling release bundles ship platform-native MATLAB MEX gateways for
Windows x64 (`mexw64`), Linux x86_64 (`mexa64`), and Apple Silicon macOS
(`mexmaca64`). These prebuilt gateways are built and staged-tested with MATLAB
R2023b, the oldest supported MATLAB release that provides native Apple Silicon
MEX support; document R2023b as the prebuilt compatibility floor. This does
not change the source-build MATLAB/Octave requirements. Do not imply that
Intel macOS, Linux ARM64, or GNU Octave have prebuilt gateways.

For issue #1475 and TN-06 tristimulus QA, run both the independent MATLAB model
and the native reduction-method contract:

```matlab
test_colorimetry_issue_1475();
run(fullfile(repo_root, 'matlab', 'examples', ...
  'colorimetry_issue_1475.m'));
```

```powershell
$Repo = (git rev-parse --show-toplevel).Trim()
$Build = Join-Path $Repo 'msvc'
# $CmakeExe and $CtestExe are resolved as documented in docs/matlab-bindings.md.
& $CmakeExe --build $Build --config Release --target iccColorimetryMethodsTest -- /m
$ColorimetryTestArgs = @(
  '--test-dir', $Build
  '-C', 'Release'
  '-R', '^iccdev\.colorimetry-methods$'
  '--output-on-failure'
  '--no-tests=error'
)
& $CtestExe @ColorimetryTestArgs
```

Shell `export` is valid only in explicitly labelled Unix shell examples. In
MATLAB use `setenv('ICCDEV_BUILD_DIR', build_dir)`; in Windows PowerShell use
`$env:ICCDEV_BUILD_DIR = $Build`.

## Dependencies

- MATLAB R2015b+ or GNU Octave 6+
- Pre-built IccProfLib2-static library (run cmake build first)
- C++ compiler supported by MATLAB's MEX infrastructure

## Common Pitfalls

- `build_mex.m` expects the iccDEV CMake build to be completed first. Use the
  platform-specific argument-array workflow in `docs/matlab-bindings.md`;
  avoid Bash operators such as `&&` and `$(nproc)` in PowerShell instructions.
- A minimum-target Windows build must explicitly run
  `Build/Cmake/StageWindowsRuntime.cmake` as documented before launching native
  tools. The default unified runtime disables per-target vcpkg DLL copying;
  only `ALL_BUILD` includes runtime staging automatically. Missing third-party
  DLLs can produce `0xC0000135` even when the executable exists.
- `iccdev.plot` also requires the `iccProfilePlot` executable. Build that CMake
  target and keep its build root in `ICCDEV_BUILD_DIR`, or pass `BuildDir` or
  `PlotTool` explicitly. Plotting requires MATLAB R2016b+ or GNU Octave 7.1+
  with `jsondecode` and a Java-enabled runtime.
- `iccdev.qa.audit_pawg_q1` requires `iccPawgReport`, `jsondecode`, and a
  Java-enabled runtime. Keep `iccPawgReport` in the minimum Release target
  list used by `docs/matlab-bindings.md`; build
  `iccPawgQ1QualityContractTest` for native agreement evidence, and verify
  `$Build\bin\Release\iccPawgReport.exe` exists before running
  `run_local_qa()`. Compare against its structured Q1 JSON metrics rather than
  parsing the human-readable detail string;
  MATLAB must calculate PCS decoding, CIEDE2000, aggregation, and verdicts
  independently rather than using native metrics as its result. Both paths use
  IccProfLib CMM transforms and must reject grids above the shared sample budget.
- `iccdev.to_json` and `iccdev.from_json` require a Java-enabled runtime plus
  the `iccToJson` and `iccFromJson` executables. Build and stage both tools
  before running `test_json_bindings`; do not add the package `private/`
  directory to MATLAB's global path to reach the process bridge.
- Windows release artifacts must retain `iccToJson.exe`, `iccFromJson.exe`,
  `iccPawgReport.exe`, `matlab/tests/test_json_bindings.m`,
  `matlab/tests/test_lut_type_range.m`,
  `matlab/+iccdev/+qa/audit_pawg_q1.m`, its three calculation helpers,
  `matlab/tests/test_pawg_q1.m`, and
  `Testing/sRGB_v4_ICC_preference.icc` plus
  `Testing/ApplyDataFiles/test-profiles/sRGB_D65_MAT.icc`. Staged QA must put
  the bundle root on
  MATLAB's `PATH` before `run_local_qa()` so the flat packaged tool is found.
- Linux and macOS release artifacts must retain their expected MEX extension,
  the complete `matlab/` package and QA tree, the native tools used by MATLAB
  tests, and the repository-relative gamma, HEIF, and colorimetry fixtures.
  Run the staged MATLAB QA on the native platform before artifact upload, then
  verify the downloaded payloads again in the release packaging job.
- MATLAB Desktop can start in the repository root or `matlab/`. Derive the root
  by checking for `Build/Cmake`; do not blindly append another `matlab` segment
  to `pwd`.
- `test_add_docker_path` validates the helper but does not permanently change
  MATLAB's PATH. If Docker QA is skipped, select the directory containing the
  Docker CLI, call `add_docker_path`, verify `system('docker version')`, and
  rerun Docker and local QA.
- Normal MATLAB/Octave builds reject Debug-only `IccProfLib2` libraries. Use a
  Release iccDEV build, or call `build_mex('Debug', true)` only with a compatible
  debug MATLAB/Octave runtime.
- A static `IccProfLib2` built with `ICC_USE_ZLIB=ON` requires zlib at MEX link
  and load time. `build_mex.m` must read the selected build's `CMakeCache.txt`,
  link the matching vcpkg import library on Windows, and stage its runtime DLL
  beside the MEX binary.
- MATLAB package `private/` directories cannot be added to the global path.
  Native-only tests must call the hidden package bridge rather than invoking
  `icc_mex` directly from `matlab/tests`.
- The handle registry is global -- calling `clear mex` invalidates all handles.
  Always close profiles explicitly before clearing MEX state.
- MATLAB's MEX compiler may differ from the system compiler.
  Use `mex -setup C++` to configure if build fails.
- MATLAB loads its bundled `MSVCP140.dll`, which can be older than the MSVC
  toolset that builds the MEX. Keep `/D_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR`
  in the Windows `build_mex.m` flags and do not add C++ synchronization
  primitives to the gateway; MATLAB serializes MEX entry-point calls.
- Linux MATLAB preloads its bundled `libstdc++.so.6` and prepends it to
  `LD_LIBRARY_PATH`. MATLAB's stock Linux `LINKLIBS` names `-lstdc++`, which
  overrides `-static-libstdc++`; keep the Linux `build_mex.m` `LINKLIBS`
  override and its `readelf` check that the gateway has no shared
  `libstdc++` dependency. Launch native tools through
  `iccdev.qa.native_library_path` so
  they use staged libraries and the host C++ runtime (covered by
  `test_native_library_path`).
- Canonical workflow and troubleshooting: `docs/matlab-bindings.md`.
- Repeatable agent workflow: `.github/skills/matlab-bindings-test/SKILL.md`.
- Keep `matlab.prj`, `matlab/resources/`, and MATLAB-generated project control
  files local-only. Review staged and untracked files before pushing.
