# iccdev - MATLAB/Octave Bindings for RefIccMAX

MATLAB bindings for the [RefIccMAX (iccDEV)](https://github.com/InternationalColorConsortium/iccDEV)
ICC color profile library, built as a MEX extension.

## Features

- **Read ICC profiles** - open and inspect ICC v2/v4/v5 (iccMAX) profile headers
- **Color transforms** - build multi-profile CMM pipelines and apply pixel transforms
- **Thread-safe apply** - create per-thread apply handles
- **MATLAB OOP** - classes in `+iccdev` package namespace
- **Profile plots** - render data from the `iccProfilePlot` visualization model
- **CIEDE2000** - compare one or more corresponding CIELAB colour pairs
- **IccJSON conversion** - convert profiles to editable JSON and JSON back to ICC bytes
- **HEIF ICC inspection** - report embedded ICC properties in HEIF, HEIC, and AVIF images
- **PAWG Q1 audit** - independently calculate metrics over shared CMM transforms and compare structured native results
- **NumPy-compatible** - handles column-major <-> row-major transpose automatically
- **Compatible** - MATLAB R2015b+ and GNU Octave 6+

## Requirements

- MATLAB R2015b+ (with MEX compiler) or GNU Octave 6+
- C++17 compiler (MSVC, GCC, or Clang)
- IccProfLib2 built (static library)

`iccdev.plot` additionally requires MATLAB R2016b+ or GNU Octave 7.1+ for
`jsondecode`, plus a Java-enabled runtime for shell-free process execution.
The PAWG Q1 audit has the same runtime requirements and also requires the
`iccPawgReport` executable. IccJSON conversion requires the same Java-enabled
runtime plus `iccToJson` and `iccFromJson`.
`iccdev.heif_dump` requires the same Java-enabled runtime plus `iccHeifDump`.
If `usejava('jvm')` is false because your MATLAB release does not include a
Java runtime, install a supported JRE and select it with `jenv`.

## Quick Start

Prebuilt release bundles include native MEX gateways for Windows x64, Linux
x86_64, and Apple Silicon macOS, built and tested with MATLAB R2023b. GNU
Octave and other architectures continue to use the source-build workflow below.
See <a href="https://github.com/InternationalColorConsortium/iccDEV/blob/master/docs/using-iccdev.md">docs/using-iccdev.md</a> for prebuilt
installation and compatibility details.

Windows MATLAB Desktop users should follow the portable MSVC/vcpkg setup,
persistent `MATLABPATH` configuration, and Docker interoperability workflow in
[`docs/matlab-bindings.md`](../docs/matlab-bindings.md). The shell commands
below are for single-config Unix-like builds.

### 1. Build IccProfLib2

```bash
cmake -S Build/Cmake -B build-matlab-full \
  -DCMAKE_BUILD_TYPE=Release \
  -DENABLE_TESTS=ON \
  -DENABLE_TOOLS=ON \
  -DENABLE_ICCXML=ON \
  -DENABLE_ICCJSON=ON \
  -DENABLE_IMAGE_TOOLS=ON \
  -DENABLE_CMM_TOOLS=ON
cmake --build build-matlab-full -j$(nproc)
ctest --test-dir build-matlab-full --output-on-failure --no-tests=error
```

### 2. Build the MEX extension

```matlab
repo_root = pwd;
if exist(fullfile(repo_root, 'Build', 'Cmake'), 'dir') ~= 7
  repo_root = fileparts(repo_root);
end
assert(exist(fullfile(repo_root, 'Build', 'Cmake'), 'dir') == 7);
cd(repo_root);
addpath(fullfile(repo_root, 'matlab'));
build_mex('BuildDir', fullfile(repo_root, 'build-matlab-full'));
```

Or set the build directory for the current MATLAB process:

```matlab
setenv('ICCDEV_BUILD_DIR', fullfile(repo_root, 'build-matlab-full'));
build_mex();
```

For a Unix shell that launches MATLAB or Octave, the equivalent is:

```bash
export ICCDEV_BUILD_DIR="$PWD/build-matlab-full"
```

Do not enter `export` in MATLAB or PowerShell. From MATLAB, use `setenv`:

```matlab
setenv('ICCDEV_BUILD_DIR', fullfile(repo_root, 'build-matlab-full'));
build_mex();
```

### 3. Use it

```matlab
repo_root = pwd;
if exist(fullfile(repo_root, 'Build', 'Cmake'), 'dir') ~= 7
  repo_root = fileparts(repo_root);
end
cd(repo_root);
addpath(fullfile(repo_root, 'matlab'));
profile_path = fullfile(repo_root, 'Testing', ...
  'sRGB_v4_ICC_preference.icc');

assert(exist(profile_path, 'file') == 2);

% Read a checked-in profile
p = iccdev.IccProfile(profile_path);
hdr = p.header();
fprintf('Version: %s\n', hdr.versionString);
fprintf('Color space: %s\n', iccdev.sig_to_str(uint32(hdr.colorSpace)));
p.close();

% Checked-in self-transform smoke
cmm = iccdev.IccCmm();
cmm.attach(profile_path, 'intent', iccdev.RenderingIntent.Perceptual);
cmm.attach(profile_path);
cmm.begin();

result = cmm.apply([0.5, 0.3, 0.1]);
fprintf('Result: [%.4f, %.4f, %.4f]\n', result);

% Bulk transform (N x channels matrix)
pixels = rand(1000, 3, 'single');
results = cmm.apply(pixels);

cmm.close();
```

## API Reference

### Classes

| Class or constructor | Description |
|----------------------|-------------|
| `iccdev.IccProfile(profile_path, ...)` | Open an ICC profile and inspect its header |
| `iccdev.IccCmm()` | Build and apply a multi-profile transform |
| `cmm.get_apply()` | Create an `iccdev.IccApply` thread-safe handle; do not construct it directly |

### Constants

| Class | Description |
|-------|-------------|
| `iccdev.ColorSpace` | ICC color space signatures (RGB, CMYK, Lab, XYZ, ...) |
| `iccdev.RenderingIntent` | Perceptual, RelativeColorimetric, Saturation, Absolute |
| `iccdev.Interpolation` | Linear, Tetrahedral |

### Functions

| Function | Description |
|----------|-------------|
| `iccdev.sig_to_str(sig)` | Convert 4-byte ICC signature to ASCII string |
| `iccdev.to_json(profile, ...)` | Convert an ICC profile to IccJSON text with `iccToJson` |
| `iccdev.from_json(json, ...)` | Convert IccJSON text or a JSON file to ICC bytes with `iccFromJson` |
| `iccdev.heif_dump(image, ...)` | Report HEIF, HEIC, or AVIF ICC properties with `iccHeifDump` |
| `iccdev.plot(profile, ...)` | Render all graph visualizations exposed by `iccProfilePlot` |
| `iccdev.qa.delta_e_2000(lab1, lab2)` | Calculate CIEDE2000 for equal-sized `N`-by-3 CIELAB arrays |
| `iccdev.qa.audit_pawg_q1(profile, ...)` | Calculate PAWG Q1 metrics and compare them with `iccPawgReport --json` |
| `iccdev.qa.check_luminance_normalization()` | Reproduce spectral-viewing luminance scaling and warning-window checks |
| `iccdev.qa.check_colorimetry_issue_1475()` | Compare legacy and registry D50 spectral reductions |
| `iccdev.docker_available(image)` | Check Docker daemon and image availability |
| `iccdev.docker_validate(profile, ...)` | Run containerized dump and round-trip validation |
| `add_docker_path(directory)` | Add a user-selected Docker CLI directory to the current MATLAB process |
| `build_mex(...)` | Build the MEX extension |
| `run_local_qa()` | Run local MEX regression and stress checks |
| `run_gamma_qa()` | Verify issue #815 curveType u8Fixed8 gamma decoding |
| `run_docker_qa(image)` | Validate the published container and output contract |

Constructors and functions require the arguments shown above. Only enum classes
such as `iccdev.RenderingIntent` and `iccdev.Interpolation` are intended to be
entered by name for direct display. Missing required arguments produce an
actionable error containing a working invocation. See the verified
[interactive API smoke examples](../docs/matlab-bindings.md#interactive-api-smoke-examples)
for complete commands covering profiles, CMM transforms, `IccApply`,
signatures, and plots.

### IccJSON conversion

Build `iccToJson` and `iccFromJson`, then convert a checked-in profile:

```matlab
json_text = iccdev.to_json(fullfile('Testing', ...
  'sRGB_v4_ICC_preference.icc'));
profile_bytes = iccdev.from_json(json_text);
```

`from_json` also accepts an existing JSON file path. It treats other scalar
text as UTF-8 JSON content and returns a `uint8` column vector. Both functions
run the native tools through a Java process without a shell, preserve the
native parser diagnostics, and do not produce an ICC result after a parse
failure. File imports are disabled by default; pass
`'AllowFileImports', true` only for trusted local JSON with sidecars.

`test_json_bindings` exercises checked-in ICC.1/v4 and ICC.2/v5 profiles. It
checks the specification-defined profile size, `acsp` signature, BCD version,
version-specific reserved fields, creation date/time ranges, tag-table bounds,
four-byte alignment, shared data, overlap and padding rules, and Profile ID
MD5 when an ID is present. These are binary container checks, not a claim of
complete class-specific or tag-type conformance.

### HEIF ICC inspection

`iccdev.heif_dump` invokes `iccHeifDump` through Java `ProcessBuilder`, never
a shell. It returns the native carrier metadata and IccProfLib parse statuses.
The MATLAB example opens a visible file chooser because the repository does not
ship a generic HEIF input fixture:

```matlab
run(fullfile('matlab', 'examples', 'heif_dump.m'));
```

To select a configured build without changing the process environment:

```matlab
report = iccdev.heif_dump(image_path, ...
  'BuildDir', fullfile(repo_root, 'build-matlab-full'));
fprintf('%s\n', report);
```

### CIEDE2000 colour difference

Each CIELAB colour is a row in `[L* a* b*]` order. Compare one pair with two
1-by-3 row vectors:

```matlab
delta_e = iccdev.qa.delta_e_2000( ...
  [50 2.6772 -79.7751], [50 0 -82.7485]);
```

Compare multiple corresponding pairs with equal-sized `N`-by-3 arrays. The
result contains one Delta E value per row:

```matlab
lab1 = [50 2.6772 -79.7751; 50 3.1571 -77.2803];
lab2 = [50 0 -82.7485; 50 0 -82.7485];
delta_e = iccdev.qa.delta_e_2000(lab1, lab2);
```

For a narrated, executable example:

```matlab
run('matlab/examples/ciede2000.m');
```

### iccdev.IccProfile

```matlab
repo_root = fileparts(fileparts(which('build_mex')));
profile_path = fullfile(repo_root, 'Testing', ...
  'sRGB_v4_ICC_preference.icc');
p = iccdev.IccProfile(profile_path);
p = iccdev.IccProfile(profile_path, 'lazy', false);

hdr = p.header();    % Returns struct with all header fields
p.display();         % Print header summary
p.close();
```

Header struct fields:
- `size`, `cmmId`, `version`, `deviceClass`, `colorSpace`, `pcs`
- `magic`, `platform`, `flags`, `manufacturer`, `model`
- `attributes`, `renderingIntent`, `creator`
- `illuminantX/Y/Z`, `dateYear/Month/Day/Hours/Minutes/Seconds`
- `profileId` (16-element uint8; all zero means the ID was not calculated)
- `versionString` (computed, e.g., `'4.3.0'`)

### iccdev.IccCmm

```matlab
repo_root = fileparts(fileparts(which('build_mex')));
profile_path = fullfile(repo_root, 'Testing', ...
  'sRGB_v4_ICC_preference.icc');
cmm = iccdev.IccCmm();
cmm.attach(profile_path, 'intent', iccdev.RenderingIntent.Perceptual);
cmm.attach(profile_path);
cmm.begin();

result = cmm.apply([0.5, 0.3, 0.1]);        % Single pixel
results = cmm.apply(rand(100, 3, 'single')); % Bulk

ah = cmm.get_apply();  % Thread-safe handle
r = ah.apply([0.5, 0.3, 0.1]);
ah.close();

cmm.close();
```

`IccApply` keeps its parent `IccCmm` object alive while the apply handle is open.
If the parent CMM is closed explicitly, child apply handles are invalidated and
subsequent `apply()` calls raise `iccdev:parentClosed` instead of using freed
native state.

## Build Configuration

### Windows (MSVC)

Configure and build a Release tree with the same MSVC toolchain MATLAB reports
from `mex.getCompilerConfigurations('C++', 'Selected')`. The canonical
PowerShell workflow in
[MATLAB bindings and QA](../docs/matlab-bindings.md#windows-desktop-setup)
derives the checkout, MATLAB, Visual Studio, and vcpkg paths and uses argument
arrays to avoid quoting and line-continuation errors.

```powershell
$Repo = (git rev-parse --show-toplevel).Trim()
$Build = Join-Path $Repo 'msvc'
# Discover $Toolchain and $CmakeExe as documented in docs/matlab-bindings.md.
$ConfigureArgs = @(
  '-S', (Join-Path $Repo 'Build\Cmake')
  '-B', $Build
  '-G', 'Visual Studio 17 2022'
  '-A', 'x64'
  "-DCMAKE_TOOLCHAIN_FILE=$Toolchain"
  '-DENABLE_TESTS=ON'
  '-DENABLE_TOOLS=ON'
  '-DENABLE_IMAGE_TOOLS=ON'
)
& $CmakeExe @ConfigureArgs
if ($LASTEXITCODE -ne 0) {
  throw "CMake configure failed with exit code $LASTEXITCODE."
}
$BuildArgs = @(
  '--build', $Build
  '--config', 'Release'
  '--target', 'IccProfLib2-static', 'IccJSON2-static', 'iccToJson',
    'iccFromJson', 'iccHeifDump', 'iccProfilePlot', 'iccPawgReport',
    'iccPawgQ1QualityContractTest'
  '--', '/m'
)
& $CmakeExe @BuildArgs
if ($LASTEXITCODE -ne 0) {
  throw "Required MATLAB targets failed with exit code $LASTEXITCODE."
}
$StageArgs = @(
  "-DICCDEV_BUILD_DIR=$Build"
  "-DICCDEV_RUNTIME_DIR=$(Join-Path $Build 'bin\Release')"
  '-DICCDEV_CONFIG=Release'
  '-P', (Join-Path $Repo 'Build\Cmake\StageWindowsRuntime.cmake')
)
& $CmakeExe @StageArgs
if ($LASTEXITCODE -ne 0) {
  throw "Windows runtime staging failed with exit code $LASTEXITCODE."
}
$PlotTool = Join-Path $Build 'bin\Release\iccProfilePlot.exe'
$PawgTool = Join-Path $Build 'bin\Release\iccPawgReport.exe'
$ToJsonTool = Join-Path $Build 'bin\Release\iccToJson.exe'
$FromJsonTool = Join-Path $Build 'bin\Release\iccFromJson.exe'
$HeifTool = Join-Path $Build 'bin\Release\iccHeifDump.exe'
foreach ($RequiredTool in @($PlotTool, $PawgTool, $ToJsonTool, $FromJsonTool, $HeifTool)) {
  if (-not (Test-Path $RequiredTool -PathType Leaf)) {
    throw "Required MATLAB QA tool was not built: $RequiredTool"
  }
}
```

```matlab
repo_root = fileparts(fileparts(which('build_mex')));
build_mex('BuildDir', fullfile(repo_root, 'msvc'));
```

When `ICC_USE_ZLIB=ON`, `build_mex` reads `CMakeCache.txt`, links the matching
vcpkg zlib import library, and copies its runtime DLL beside `icc_mex`.
`iccToJson`, `iccFromJson`, `iccHeifDump`, `iccProfilePlot`, and
`iccPawgReport` are required QA prerequisites; do not defer any of these
targets until after MATLAB testing starts.

Then render every graph exposed by a profile:

```matlab
plots = iccdev.plot(profile_path);
```

`Visible` defaults to `on`, so this displays figures interactively. Use
`'Visible', 'off'` only for automated checks or export, and close the hidden
figures when finished:

```matlab
plots = iccdev.plot(profile_path, 'Visible', 'off');
close([plots.figure]);
```

`iccdev.plot` searches
`ICCDEV_BUILD_DIR`, common repository build directories, and `PATH`; use the
`BuildDir` or `PlotTool` option to select an explicit build.

### Linux / macOS

```matlab
repo_root = fileparts(fileparts(which('build_mex')));
build_mex('BuildDir', fullfile(repo_root, 'build-matlab-full'));
```

### GNU Octave

The following `export` is Unix shell syntax:

```bash
export ICCDEV_BUILD_DIR="$PWD/build-matlab-full"
octave --eval "addpath('matlab'); build_mex();"
```

The `export` command above is Unix-shell syntax. In MATLAB, use `setenv`; on
Windows, use PowerShell `$env:ICCDEV_BUILD_DIR = $Build`.

## Testing

For a current Windows Release MEX and build, use the no-rebuild preflight in
[MATLAB bindings and QA](../docs/matlab-bindings.md#reuse-an-existing-mex-for-matlab-qa).
The same entry point can be run from the repository root:

```matlab
repo_root = pwd;
assert(exist(fullfile(repo_root, 'Build', 'Cmake'), 'dir') == 7, ...
  'Start MATLAB in the iccDEV repository root.');
build_dir = fullfile(repo_root, 'msvc');
setenv('ICCDEV_BUILD_DIR', build_dir);
assert(isfile(fullfile(build_dir, 'bin', 'Release', ...
  'iccProfilePlot.exe')), 'Build iccProfilePlot before MATLAB QA.');
assert(isfile(fullfile(build_dir, 'bin', 'Release', ...
  'iccPawgReport.exe')), 'Build iccPawgReport before MATLAB QA.');
assert(isfile(fullfile(build_dir, 'bin', 'Release', ...
  'iccToJson.exe')), 'Build iccToJson before MATLAB QA.');
assert(isfile(fullfile(build_dir, 'bin', 'Release', ...
  'iccFromJson.exe')), 'Build iccFromJson before MATLAB QA.');
assert(isfile(fullfile(build_dir, 'bin', 'Release', ...
  'iccHeifDump.exe')), 'Build iccHeifDump before MATLAB QA.');
addpath(fullfile(repo_root, 'matlab'));
addpath(fullfile(repo_root, 'matlab', 'tests'));
summary = run_ci_qa();
disp(summary);
```

`run_ci_qa` includes the regression suite, PAWG Q1, native HEIF smoke,
plotting, profile, bulk transform, apply-handle, and missing-profile checks.
It requires a Java-enabled runtime and a platform-native private MEX gateway.

### Spectral TIFF assurance and viewer

Use `ICCDEV_BUILD_DIR` from this checkout; binaries from another revision may
lack `--split`. In the PowerShell session configured above, build the TIFF
tools and check the CLI before running MATLAB:

```powershell
& $CmakeExe --build $Build --config Release --target iccTiffDump iccSpecSepToTiff -- /m
if ($LASTEXITCODE -ne 0) { throw 'The spectral TIFF tools failed to build.' }
& $CmakeExe @StageArgs
if ($LASTEXITCODE -ne 0) { throw 'Windows runtime staging failed.' }
$SpecSepTool = Join-Path $Build 'bin\Release\iccSpecSepToTiff.exe'
$SpecSepHelp = & $SpecSepTool --help 2>&1 | Out-String
if ($LASTEXITCODE -ne 0 -or $SpecSepHelp -notmatch '--split') {
  throw 'iccSpecSepToTiff lacks --split; build this checkout, not another revision.'
}
$env:ICCDEV_BUILD_DIR = $Build
```

From the repository root in MATLAB R2016b or later, the assurance script
compares all 81 decoded cow bands after split/reassembly. It also checks the
clean 2-by-2 bi-spectral fixture's grayscale pixels and ICC.2 profile bytes:

```matlab
repo_root = pwd;
setenv('ICCDEV_BUILD_DIR', fullfile(repo_root, 'msvc'));
run(fullfile(repo_root, 'matlab', 'examples', 'spectral_tiff_assurance.m'));
```

The optional viewer script uses the Hyperspectral Imaging Library for Image
Processing Toolbox in desktop MATLAB R2025a or later. It checks the supplied
`380:5:780` wavelength vector against the 81 imported bands before opening
the viewer:

```matlab
repo_root = pwd;
run(fullfile(repo_root, 'matlab', 'examples', 'spectral_viewer.m'));
```

Viewer false color is not an ICC spectral-to-display transform. The original
MetaCow image has a visible RIT attribution strip; use the synthetic fixtures
for watermark-free image QA. See the
[spectral TIFF guidance](../docs/matlab-bindings.md#spectral-tiff-assurance-and-viewer)
for requirements and interpretation.

Run the PAWG Q1 audit directly when investigating round-trip quality:

```matlab
result = iccdev.qa.audit_pawg_q1( ...
  fullfile('Testing', 'sRGB_v4_ICC_preference.icc'));
assert(result.passed);
```

For a focused check, verify the ICC.1 `curveType` gamma calculation used by issue
[#815](https://github.com/InternationalColorConsortium/iccDEV/issues/815)
and PR
[#808](https://github.com/InternationalColorConsortium/iccDEV/pull/808):

```matlab
run_gamma_qa();
```

The checked-in fixture stores 565 as a `u8Fixed8Number`, so the decoded gamma is
`565 / 256 = 2.20703125` exactly. The library's normalized internal storage is
`565 / 65535` held in an `icFloatNumber`, so reconstructing it as
`stored * 65535 / 256` gives `2.2070311898824` -- within `gamma * 2^-24` of the
encoded value, not equal to it, and still rounding back to 565.

Validate the compiled library against the same arithmetic across all four
`gamma-*.icc` fixtures:

```powershell
$NativeBuildArgs = @(
  '--build', $Build
  '--config', 'Release'
  '--target', 'iccCurveGammaU8Fixed8Test'
)
& $CmakeExe @NativeBuildArgs
$NativeTestArgs = @(
  '--test-dir', $Build
  '-C', 'Release'
  '-R', '^iccdev\.curve-gamma-u8fixed8$'
  '--output-on-failure'
  '--no-tests=error'
)
ctest @NativeTestArgs
```

Validate the same profile with the published container:

```matlab
run_docker_qa();
run('matlab/examples/docker_interop.m');
```

Interactive QA selects
`ghcr.io/internationalcolorconsortium/iccdev:latest` by default, pulls it once,
and executes its resolved repository digest. The result records the requested
selector in `image`, the executed digest in `resolvedImage`, and the OCI source
revision in `sourceRevision`. Hosted CI passes an immutable digest so repeated
workflow runs test the same image.

If Docker is installed but is not on the PATH inherited by MATLAB Desktop,
select its CLI directory explicitly:

```matlab
docker_cli_directory = uigetdir('', 'Select the directory containing the Docker CLI');
assert(~isequal(docker_cli_directory, 0), 'Docker CLI directory selection was cancelled.');
add_docker_path(docker_cli_directory);
assert(system('docker version') == 0, 'Docker Desktop is not available.');
run_docker_qa();
```

The helper validates the selected directory and executable, updates only the
current MATLAB process, and does not run Docker or QA automatically.

Reproduce the issue #1811 spectral-viewing luminance calculations without
building the MEX gateway:

```matlab
addpath('matlab');
addpath('matlab/tests');
test_luminance_normalization();
run('matlab/examples/luminance_normalization.m');
```

Validate the compiled `CIccInfo::CheckLuminance` implementation separately
from a CMake tree configured with `ENABLE_TESTS=ON`:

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
ctest @NativeTestArgs
```

Reproduce issue
[#1475](https://github.com/InternationalColorConsortium/iccDEV/issues/1475)
by comparing the legacy 5 nm D50 direct sum with the registry-loaded 10 nm
weighting table:

```matlab
repo_root = fileparts(fileparts(which('build_mex')));
addpath(fullfile(repo_root, 'matlab'));
addpath(fullfile(repo_root, 'matlab', 'tests'));
test_colorimetry_issue_1475();
run(fullfile(repo_root, 'matlab', 'examples', ...
  'colorimetry_issue_1475.m'));
```

On Windows, build and run the compiled control from 64-bit PowerShell. The
local Windows build root is always `repo\msvc`:

```powershell
$Repo = (git rev-parse --show-toplevel).Trim()
$Build = Join-Path $Repo 'msvc'
& $CmakeExe --build $Build --config Release --target iccColorimetryMethodsTest -- /m
$ColorimetryTestArgs = @(
  '--test-dir', $Build
  '-C', 'Release'
  '-R', '^iccdev\.colorimetry-methods$'
  '--output-on-failure'
  '--no-tests=error'
)
ctest @ColorimetryTestArgs
```

The MATLAB check parses the tables directly from `IccTagBasic.cpp` and
`IccColorimetry.cpp`. For a perfect diffuser under D50 with the CIE 1931
2-degree observer, the legacy path produces `Z=0.824679094` while the registry
table produces `Z=0.825128117`, a gap of `-0.000449`.

The decisive control derives a complete 10 nm weighting operator from the same
legacy 5 nm SPD and CMFs. It reproduces the 5 nm perfect-diffuser white to
floating-point precision. Directly re-summing every second sample instead moves
`Z` by `-0.000622`; that is a different coarse-grid algorithm, not the weighting
method recommended by TN-06.

For this white-point comparison, the remaining gap is therefore in the source
tables, not the 10 nm weighting representation. This conclusion does not
generalize to non-flat measured spectra, where the choice of reduction method
remains material.

The report labels the decimal-literal source model separately from the
compiled-float model. Registry float32 literal rounding changes a channel by
less than `7e-9`; the native CTest remains authoritative for compiled behavior.

Which path is "closer" is a choice of reference, so the check pins both
directions: against CIE 15 (`Z=0.82521`) the registry table wins
(`-0.000082` versus `-0.000531`), while against the ICC PCS illuminant
`icD50XYZ` (`Z=0.8249`, what the native test anchors the legacy path to) the
legacy path wins (`-0.000221` versus `+0.000228`).

Note the registry table is reachable through `IccColorimetry` but is not yet on
any live path: `CIccColorimetricCalculator` is referenced only by the
colorimetry-methods regression test, so this is a parallel API rather than a
change to what the CMM currently computes.

Issue
[#1451](https://github.com/InternationalColorConsortium/iccDEV/issues/1451)
is related but remains a separate ingestion concern: `iccPawgReport` currently
requires measured Lab or XYZ columns and does not derive PCS values from
spectral-only characterization rows.

The MATLAB check is an independent source-table arithmetic model. The native
CTest is authoritative for the compiled reduction-method contract; both should
pass.

Build and run the native issue #1475 contract from PowerShell:

```powershell
$ColorimetryBuildArgs = @(
  '--build', $Build
  '--config', 'Release'
  '--target', 'iccColorimetryMethodsTest'
)
& $CmakeExe @ColorimetryBuildArgs
$ColorimetryTestArgs = @(
  '--test-dir', $Build
  '-C', 'Release'
  '-R', '^iccdev\.colorimetry-methods$'
  '--output-on-failure'
  '--no-tests=error'
)
ctest @ColorimetryTestArgs
```

See [MATLAB bindings and QA](../docs/matlab-bindings.md) for the Windows
desktop workflow, profile generation, WSL2 boundaries, troubleshooting, and
repeatable validation checklist.

## License

BSD 3-Clause - same as the parent RefIccMAX project. See [LICENSE.md](../LICENSE.md).
