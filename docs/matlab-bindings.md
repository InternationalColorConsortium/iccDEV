# MATLAB Bindings and QA

The `matlab/` tree provides a MATLAB/Octave MEX gateway and an object-oriented
package for profile inspection, color transforms, and profile visualization.

## Windows Desktop Setup

Run the following commands from the repository root in 64-bit PowerShell. The
setup derives paths from the checkout and installed tools; do not copy a
machine-specific checkout, MATLAB, Visual Studio, or vcpkg path into shared
instructions.

Discover the checkout, MATLAB, Visual Studio, and vcpkg:

```powershell
$ErrorActionPreference = 'Stop'
$Repo = (git rev-parse --show-toplevel).Trim()
$Build = Join-Path $Repo 'msvc'

$MatlabCommand = Get-Command matlab -ErrorAction SilentlyContinue
if ($MatlabCommand) {
  $MatlabExe = $MatlabCommand.Source
} else {
  $MatlabPattern = Join-Path $env:ProgramFiles 'MATLAB\*\bin\matlab.exe'
  $MatlabExe = Get-ChildItem $MatlabPattern |
    Sort-Object FullName -Descending |
    Select-Object -First 1 -ExpandProperty FullName
}
if (-not $MatlabExe) {
  throw 'MATLAB was not found on PATH or under Program Files.'
}

$VsInstallerDir = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer'
$VsWhere = Join-Path $VsInstallerDir 'vswhere.exe'
if (-not (Test-Path $VsWhere)) {
  throw 'vswhere.exe was not found. Install Visual Studio Build Tools.'
}
$VsWhereArgs = @(
  '-latest'
  '-version', '[17.0,18.0)'
  '-products', '*'
  '-requires', 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64'
  '-property', 'installationPath'
)
$VsInstall = & $VsWhere @VsWhereArgs
if (-not $VsInstall) {
  throw 'A Visual Studio installation with the MSVC x64 tools was not found.'
}

$CmakeCommand = Get-Command cmake -CommandType Application -ErrorAction SilentlyContinue
if ($CmakeCommand) {
  $CmakeExe = $CmakeCommand.Source
} else {
  $CmakeExe = Join-Path $VsInstall 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
}
if (-not (Test-Path -LiteralPath $CmakeExe -PathType Leaf)) {
  throw 'CMake was not found on PATH or in Visual Studio. Install the CMake component.'
}

# CTest ships beside CMake. Use that copy so both tools come from one install.
$CtestExe = Join-Path (Split-Path -Parent $CmakeExe) 'ctest.exe'
if (-not (Test-Path -LiteralPath $CtestExe -PathType Leaf)) {
  throw "ctest.exe was not found beside $CmakeExe. Install the CMake component."
}

if ($env:VCPKG_ROOT) {
  $VcpkgRoot = $env:VCPKG_ROOT
} else {
  $VcpkgRoot = Join-Path $VsInstall 'VC\vcpkg'
}
$Toolchain = Join-Path $VcpkgRoot 'scripts\buildsystems\vcpkg.cmake'
if (-not (Test-Path $Toolchain)) {
  throw "The vcpkg CMake toolchain was not found at $Toolchain."
}
```

Confirm that MATLAB has an installed C++ compiler:

```powershell
& $MatlabExe -batch @"
cfg = mex.getCompilerConfigurations('C++', 'Selected');
assert(~isempty(cfg), 'No C++ MEX compiler is selected. Run mex -setup C++.');
assert(contains(cfg.Name, 'Microsoft Visual C++ 2022'), ...
  'Select Microsoft Visual C++ 2022 with mex -setup C++.');
disp(cfg.Name);
"@
if ($LASTEXITCODE -ne 0) {
  throw "MATLAB compiler discovery failed with exit code $LASTEXITCODE."
}
```

Configure and build a 64-bit Release static library. Argument arrays avoid
PowerShell line-continuation and quoting failures:

```powershell
$ConfigureArgs = @(
  '-S', (Join-Path $Repo 'Build\Cmake')
  '-B', $Build
  '-G', 'Visual Studio 17 2022'
  '-A', 'x64'
  "-DCMAKE_TOOLCHAIN_FILE=$Toolchain"
  '-DVCPKG_TARGET_TRIPLET=x64-windows'
  '-DENABLE_TOOLS=ON'
  '-DENABLE_ICCXML=ON'
  '-DENABLE_ICCJSON=ON'
  '-DENABLE_IMAGE_TOOLS=ON'
  '-DENABLE_CMM_TOOLS=ON'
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
    'iccApplyNamedCmm', 'iccFromXml', 'iccDumpProfile'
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
$HeifTool = Join-Path $Build 'bin\Release\iccHeifDump.exe'
$XmlTool = Join-Path $Build 'bin\Release\iccFromXml.exe'
$DumpTool = Join-Path $Build 'bin\Release\iccDumpProfile.exe'
foreach ($RequiredTool in @($PlotTool, $PawgTool, $HeifTool, $XmlTool, $DumpTool)) {
  if (-not (Test-Path $RequiredTool -PathType Leaf)) {
    throw "Required MATLAB QA tool was not built: $RequiredTool"
  }
}
```

The preceding targets cover MEX, IccJSON conversion, plotting, PAWG Q1
and the native destination black point comparison. Do not remove
`iccPawgReport`: `run_local_qa()` invokes `test_pawg_q1()`, which requires that
executable.
The explicit runtime-staging step is required for this minimum-target build:
the default unified Windows runtime disables per-target vcpkg DLL copying.
Without staging, native tools can exist but fail to start with `0xC0000135`
(missing DLL). The full `ALL_BUILD` target below includes runtime staging.
To build every enabled Windows library, tool, and helper instead:

```powershell
$AllBuildArgs = @(
  '--build', $Build
  '--config', 'Release'
  '--target', 'ALL_BUILD'
  '--', '/m'
)
& $CmakeExe @AllBuildArgs
if ($LASTEXITCODE -ne 0) {
  throw "Complete Windows build failed with exit code $LASTEXITCODE."
}
```

Build the gateway in a batch MATLAB process:

```powershell
$env:ICCDEV_BUILD_DIR = $Build
$env:ICCDEV_REPO_ROOT = $Repo
& $MatlabExe -batch @"
repo_root = getenv('ICCDEV_REPO_ROOT');
cd(repo_root);
addpath(fullfile(repo_root, 'matlab'));
build_mex();
"@
if ($LASTEXITCODE -ne 0) {
  throw "MEX build failed with exit code $LASTEXITCODE."
}
```

The build script selects a Release `IccProfLib2` library. If the selected CMake
tree has `ICC_USE_ZLIB=ON`, it also links the matching Windows import library
and stages the runtime DLL beside `icc_mex.mexw64`. The Windows vcpkg
manifest uses `libz.lib` and `libz.dll` for Release with zlib 1.4. Debug
uses `libzd.lib` and `libzd.dll`. Older dependency exports can use `z.lib`
and `z.dll`.

The rolling release bundles include the MATLAB tree and a platform-native MEX
gateway: `icc_mex.mexw64` for Windows x64, `icc_mex.mexa64` for Linux x86_64,
and `icc_mex.mexmaca64` for Apple Silicon macOS. All three are built and
staged-tested with MATLAB R2023b and are expected to load in R2023b or later.
This is the compatibility floor for the prebuilt release binaries; source
builds remain available for the broader MATLAB/Octave versions described in
the requirements above.

Plotting, PAWG, IccJSON, HEIF and native QA use the shared native-process
launcher: .NET in Windows MATLAB and a POSIX shell with literal argument
quoting on macOS and Linux. No separate language runtime is required.
Native CLI wrappers are unavailable in Windows GNU Octave; use GNU Octave
on a POSIX host. The profile/CMM MEX gateway and independent calculations
are unaffected.

The Windows archive also includes the MEX zlib runtime when required by its
build. It preserves the repository-relative support paths used by QA and
examples:

- `Testing/` for profile and luminance fixtures.
- `Testing/ApplyDataFiles/test-profiles/sRGB_D65_MAT.icc` for ICC.2/v5
  IccJSON structure coverage.
- `iccToJson.exe` and `iccFromJson.exe` at the bundle root for IccJSON
  conversion.
- `iccHeifDump.exe` at the bundle root for MATLAB HEIF ICC inspection.
- `matlab/tests/test_heif_dump_native.m` and its three fixtures under
  `.github/ci/test-data/heif/`: `valid-prof.heic`, `nclx-only.heif`, and
  `invalid-ipma-index.heic` for valid ICC, no-ICC, and malformed-input checks.
- `iccPawgReport.exe` at the bundle root for MATLAB/native Q1 comparison.
- `matlab/+iccdev/+qa/audit_pawg_q1.m`, its calculation helpers, and
  `matlab/tests/test_pawg_q1.m`.
- `matlab/tests/test_json_bindings.m` for ICC-to-JSON-to-ICC round-trip and
  malformed-input coverage.
- `matlab/tests/test_lut_type_range.m` for the complete IccProfLib
  `icXformLutType` boundary.
- `matlab/tests/test_usage_guidance.m` and
  `matlab/tests/fixtures/default_usage_examples.txt` for actionable default
  command errors.
- `matlab/tests/test_delta_e_2000.m` and `matlab/examples/ciede2000.m` for
  single- and multiple-pair CIEDE2000 teaching and regression coverage.
- `.github/ci/regression/gamma-2.20703125.icc` for gamma QA.
- `matlab/tests/test_destination_bpc.m` and
  `.github/ci/test-data/issue-3144-specsep-cmyk/profile.icc` for destination
  black point compensation (BPC).
- `IccProfLib/IccTagBasic.cpp` and `IccProfLib/IccColorimetry.cpp` for the
  independent issue #1475 table check.

Keep those paths intact when extracting or relocating the bundle. Release CI
runs MATLAB from the staged archive tree before upload; testing only the source
checkout does not prove that the published payload is self-contained.
Run `test_heif_dump_native(bundle_root)` from the extracted MATLAB test tree
with the bundle root on `PATH` to verify its HEIF tool and fixtures together.

To make the checkout available to new MATLAB Desktop sessions without replacing
existing entries:

```powershell
$MatlabDir = Join-Path $Repo 'matlab'
$UserMatlabPath = [Environment]::GetEnvironmentVariable('MATLABPATH', 'User')
$MatlabPathEntries = @(
  $UserMatlabPath -split ';' |
    Where-Object { -not [string]::IsNullOrWhiteSpace($_) }
)
if ($MatlabPathEntries -notcontains $MatlabDir) {
  [Environment]::SetEnvironmentVariable(
    'MATLABPATH',
    (@($MatlabDir) + $MatlabPathEntries) -join ';',
    'User')
}
[Environment]::SetEnvironmentVariable('ICCDEV_BUILD_DIR', $Build, 'User')
```

Fully restart MATLAB Desktop after changing user environment variables.

### Reuse an existing MEX for MATLAB QA

If the native sources and MEX gateway have not changed since the last
successful build, run QA without rebuilding. MATLAB Desktop can start in
either the repository root or its `matlab` subdirectory. The following
preflight checks native-process support, the platform-native MEX, and every Release tool used by
`run_ci_qa` before running it:

```matlab
repo_root = pwd;
if exist(fullfile(repo_root, 'Build', 'Cmake'), 'dir') ~= 7
  repo_root = fileparts(repo_root);
end
assert(exist(fullfile(repo_root, 'Build', 'Cmake'), 'dir') == 7, ...
  'Start MATLAB in the iccDEV repository root or matlab subdirectory.');
cd(repo_root);

addpath(fullfile(repo_root, 'matlab'));
addpath(fullfile(repo_root, 'matlab', 'tests'));

if ispc()
  assert(NET.isNETSupported(), 'Windows native QA requires .NET support.');
else
  assert(exist('/bin/sh', 'file') == 2, 'Native QA requires a POSIX shell.');
end
mex_file = fullfile(repo_root, 'matlab', '+iccdev', 'private', ...
  ['icc_mex.' mexext()]);
assert(exist(mex_file, 'file') == 3, ...
  'Build the platform-native private icc_mex gateway before MATLAB QA.');

build_dir = getenv('ICCDEV_BUILD_DIR');
assert(~isempty(build_dir) && exist(build_dir, 'dir') == 7, ...
  'Set ICCDEV_BUILD_DIR to a configured iccDEV build directory.');
required_tools = {'iccToJson.exe', 'iccFromJson.exe', ...
  'iccFromXml.exe', 'iccDumpProfile.exe', ...
  'iccHeifDump.exe', 'iccProfilePlot.exe', 'iccPawgReport.exe'};
for i = 1:numel(required_tools)
  tool_file = fullfile(build_dir, 'bin', 'Release', required_tools{i});
  assert(exist(tool_file, 'file') == 2, ...
    'Build and stage %s before MATLAB QA.', required_tools{i});
end

summary = run_ci_qa();
disp(summary);
```

`run_ci_qa` checks the MEX and build directory, runs the native HEIF and
profile field checks, plotting, and the MATLAB suite, then runs two examples.
Only a separately tested Docker interoperability group may skip. Native CI
jobs do not preload the Docker image. They can report this skip while the
dedicated Linux Docker job pulls and tests its pinned image. Windows Docker
interoperability is checked separately with Docker Desktop configured for
Linux containers. A working hyperspectral viewer does not establish that
this MEX and native-tool suite passed. Rebuild the MEX only when it is missing
or its source or linked library has changed.

The Windows setup above persists `ICCDEV_BUILD_DIR`; use `setenv` only when
selecting a different configured build for the current MATLAB process.
For example:

```matlab
setenv('ICCDEV_BUILD_DIR', fullfile(repo_root, 'msvc'));
```

Shell `export` is Unix-shell syntax and must not be entered in MATLAB or
PowerShell.

### IccJSON specification QA scope

`test_json_bindings` covers both ICC.1/v4 and ICC.2/v5 checked-in profiles. It
validates the binary container requirements from ICC.1:2022 clauses 7.2 and
7.3 and the corresponding ICC.2:2023 clauses: exact profile size, `acsp`,
BCD version encoding, version-aware reserved fields, date/time ranges,
tag-table bounds and uniqueness, four-byte tag alignment, shared data ranges,
non-overlap, contiguous padding, and Profile ID MD5 when present.

This focused test does not claim complete profile conformance. Required tags,
class-specific constraints, and every tag-type payload remain the
responsibility of the native validation and dedicated conformance tooling.

### Interactive API smoke examples

Package names alone are not a universal smoke test. `iccdev.RenderingIntent`
and `iccdev.Interpolation` display their constants directly. Constructors and
functions that require arguments return an actionable error with a working
example when invoked without them.

Start from the repository root with the MATLAB package on the path:

```matlab
repo_root = pwd;
if exist(fullfile(repo_root, 'Build', 'Cmake'), 'dir') ~= 7
  repo_root = fileparts(repo_root);
end
assert(exist(fullfile(repo_root, 'Build', 'Cmake'), 'dir') == 7);
cd(repo_root);
addpath(fullfile(repo_root, 'matlab'));
addpath(fullfile(repo_root, 'matlab', 'tests'));

profile_path = fullfile(repo_root, 'Testing', ...
  'sRGB_v4_ICC_preference.icc');
assert(exist(profile_path, 'file') == 2);
```

Inspect the enum constants:

```matlab
iccdev.RenderingIntent
iccdev.Interpolation
```

Open and inspect a profile:

```matlab
profile = iccdev.IccProfile(profile_path);
header = profile.header();
disp(header.versionString);
disp(iccdev.sig_to_str(uint32(header.colorSpace)));
profile.close();
```

Create an `IccApply` handle through an initialized `IccCmm`. Do not call
`iccdev.IccApply` directly; its constructor is internal to `get_apply()`:

```matlab
cmm = iccdev.IccCmm();
cmm.attach(profile_path, ...
  'intent', iccdev.RenderingIntent.Perceptual, ...
  'interp', iccdev.Interpolation.Linear);
cmm.attach(profile_path);
cmm.begin();

apply_handle = cmm.get_apply();
result = apply_handle.apply([0.5 0.3 0.1]);
disp(result);

apply_handle.close();
cmm.close();
```

Convert a known ICC signature:

```matlab
rgb_signature = uint32(hex2dec('52474220'));
disp(iccdev.sig_to_str(rgb_signature));
```

Compare one CIELAB colour pair, then multiple corresponding pairs:

```matlab
single_delta = iccdev.qa.delta_e_2000( ...
  [50 2.6772 -79.7751], [50 0 -82.7485]);

lab1 = [50 2.6772 -79.7751; 50 3.1571 -77.2803];
lab2 = [50 0 -82.7485; 50 0 -82.7485];
multiple_delta = iccdev.qa.delta_e_2000(lab1, lab2);
disp(single_delta);
disp(multiple_delta);
```

Display the profile graphs interactively. `Visible` defaults to `on`:

```matlab
plots = iccdev.plot(profile_path);
```

For automated checks or export, create hidden figures and close them when
finished:

```matlab
plots = iccdev.plot(profile_path, 'Visible', 'off');
disp({plots.title});
close([plots.figure]);
```

Run the automated checks once:

```matlab
test_plot();
summary = run_local_qa();
assert(summary.failed == 0 && summary.skipped == 0);
```

Inspect an HEIF, HEIC, or AVIF input through the MATLAB native-tool wrapper.
The interactive example requests a real user-selected image because the
repository does not ship a generic HEIF fixture:

```matlab
run(fullfile(repo_root, 'matlab', 'examples', 'heif_dump.m'));
```

For automation, pass an existing image path and an explicit build:

```matlab
report = iccdev.heif_dump(image_path, 'BuildDir', build_dir);
disp(report);
```

The checked-in HEIF carrier QA fixtures also cover a native MATLAB smoke:

```matlab
addpath(fullfile(repo_root, 'matlab', 'tests'));
test_heif_dump_native(build_dir);
```

## Profiles

The regression suite can use profiles generated under `Testing/Display`.
Generate them with the platform-native `Testing/CreateAllProfiles.*` workflow,
or copy only canonical `.icc` outputs from a trusted build while preserving
their relative `Testing` directories. Do not copy QA logs, crash artifacts, or
other unrelated untracked files from a long-lived test checkout.

The minimum display set includes:

- `sRGB_D65_MAT.icc`
- `sRGB_D65_colorimetric.icc`
- `LCDDisplay.icc`

On Windows, generate the complete corpus from PowerShell without relying on the
caller's working directory:

```powershell
$env:PATH = (Join-Path $Build 'bin\Release') +
  [IO.Path]::PathSeparator + $env:PATH
Push-Location (Join-Path $Repo 'Testing')
try {
  & '.\CreateAllProfiles.bat'
  if ($LASTEXITCODE -ne 0) {
    throw "Profile generation failed with exit code $LASTEXITCODE."
  }
} finally {
  Pop-Location
}
```

`CreateAllProfiles.bat clean` removes only generated outputs and preserves
committed negative-test fixtures. The complete corpus contains 213 profiles.

## Spectral TIFF assurance and viewer

The spectral TIFF command-line check is separate from MATLAB's interactive
viewer. In the PowerShell session configured above, build the two TIFF tools
from this checkout and verify that its `iccSpecSepToTiff --help` advertises
`--split`. A binary from another checkout may predate that option:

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

With `ICCDEV_BUILD_DIR` pointing to this checkout's Release binaries, run the
assurance script in MATLAB R2016b or later from the repository root:

```matlab
repo_root = pwd;
setenv('ICCDEV_BUILD_DIR', fullfile(repo_root, 'msvc'));
run(fullfile(repo_root, 'matlab', 'examples', ...
  'spectral_tiff_assurance.m'));
```

It compares every decoded pixel in all 81 bands of the checked-in spectral
cow before and after split/reassembly, and compares the embedded ICC profile
bytes independently. It also checks the clean 2-by-2 bi-spectral TIFF against
its four expected grayscale values and its standalone 512-byte ICC.2 profile,
then verifies both survive extraction and split/reassembly. These are data and
profile checks, not a display-color judgment. The bi-spectral profile is an
ICC.2 fixture, not an ICS subclass example.

For an optional visual review in desktop MATLAB R2025a or later, with the
[Hyperspectral Imaging Library for Image Processing Toolbox](https://www.mathworks.com/help/images/hyperspectral-image-processing.html)
installed, run:

```matlab
repo_root = pwd;
run(fullfile(repo_root, 'matlab', 'examples', 'spectral_viewer.m'));
```

The viewer script supplies the 81 wavelengths `380:5:780` to
[`imhypercube`](https://www.mathworks.com/help/images/ref/imhypercube.html)
and checks that they match the imported band count before opening
[`hyperspectralViewer`](https://www.mathworks.com/help/images/ref/hyperspectralviewer-app.html).
The wavelength assignment is supplied by the caller; a TIFF pixel array alone
does not establish its wavelengths. The viewer's false-color image is not an
ICC-managed spectral-to-display conversion. The checked-in MetaCow source
visibly includes an RIT attribution strip, so use the small synthetic fixtures
for watermark-free image QA.

## Profile Plotting

`iccdev.plot` renders every graph visualization exposed by the data-first
`iccProfilePlot` tool. It requires MATLAB R2016b+ or GNU Octave 7.1+ for
`jsondecode`, plus .NET in Windows MATLAB or a POSIX shell on macOS and Linux
for native-process execution:

```matlab
profile_path = fullfile(repo_root, 'Testing', ...
  'sRGB_v4_ICC_preference.icc');
plots = iccdev.plot(profile_path);
```

The function renders curves, chromaticity diagrams, named-color plots, and
other graph descriptors. Raster CLUT descriptors are intentionally left to
`iccProfilePlot raster` or `iccProfileVisualizePlot`. The default `Visible`
value is `on`, so the first command above opens figures on the desktop. For
noninteractive checks or export, explicitly hide and then close the figures:

```matlab
plots = iccdev.plot(profile_path, 'Visible', 'off');
close([plots.figure]);
```

The tool is discovered through `ICCDEV_BUILD_DIR`, common repository build
directories, or `PATH`. Pass `BuildDir` or `PlotTool` when selecting another
build explicitly.

## CIEDE2000 Colour Difference

`iccdev.qa.delta_e_2000` compares corresponding CIELAB colours. Both inputs
must be equal-sized `N`-by-3 arrays, and every row must use `[L* a* b*]`
ordering. A single pair therefore uses two 1-by-3 row vectors:

```matlab
delta_e = iccdev.qa.delta_e_2000( ...
  [50 2.6772 -79.7751], [50 0 -82.7485]);
```

For multiple pairs, row 1 is compared with row 1, row 2 with row 2, and so on.
The result is an `N`-by-1 column vector:

```matlab
lab1 = [50 2.6772 -79.7751; 50 3.1571 -77.2803];
lab2 = [50 0 -82.7485; 50 0 -82.7485];
delta_e = iccdev.qa.delta_e_2000(lab1, lab2);
```

Run the focused teaching example and regression with:

```matlab
run(fullfile(repo_root, 'matlab', 'examples', 'ciede2000.m'));
test_delta_e_2000();
```

## PAWG Check Q1 Audit

`iccdev.qa.audit_pawg_q1` independently calculates the first and second
round-trip CIEDE2000 averages and maxima over transforms supplied by the shared
IccProfLib CMM, applies the native
`OK`/`WARN`/`FAIL` thresholds, and compares the result with the Q1 item from
`iccPawgReport --json`. It supports profiles whose native Q1 evaluator selects
the general `CIccCmm profile transform` model:

```matlab
profile_path = fullfile(repo_root, 'Testing', ...
  'sRGB_v4_ICC_preference.icc');
result = iccdev.qa.audit_pawg_q1(profile_path);
assert(result.passed);
```

The MATLAB path uses the same device grid, relative-colorimetric
intent, linear interpolation, colorimetric LUT selection, and disabled D2B/B2D
selection as the native general CMM evaluator. Both implementations reject a
grid above two million samples before allocation or iteration. MATLAB
independently decodes the PCS, computes CIEDE2000, and checks the native
structured, unrounded JSON metrics, sample count, model, and verdict.
`test_pawg_q1` also pins published CIEDE2000 reference vectors, Lab and XYZ PCS
decoding, and Gray/RGB/CMYK grid sizes. Run `iccPawgReport` directly when
checking the native result.

ICC.1 defines the PCS encodings and rendering intents used by this check, but
does not define the PAWG Q1 grid or the `OK`/`WARN`/`FAIL` thresholds. Those
values remain PAWG assessment policy implemented by `iccPawgReport`, rather
than ICC profile-format conformance requirements.

`iccPawgReport` is discovered through `ICCDEV_BUILD_DIR`, common build
directories, or `PATH`; use `BuildDir` or `PawgTool` to select it explicitly.

### Independent check of the HDR carrier in issue 3217

Download the [16-bit RGB PNG](https://xss.cx/2026/12/26/img/lynx-16-bits-per-channel.png)
to a local working directory. Its SHA-256 is
`97e8c97b2631dc5a241f292d5fa425370d04a85d13aafed05db66f71c4709dc2`.
The MATLAB code and default test suite never download the image.
With the native tools on your path, extract the profile and inspect the report.

```sh
iccPngDump lynx-16-bits-per-channel.png lynx-3217.icc
iccPawgReport --json lynx-3217.icc
```

The extracted profile is 26,760 bytes with SHA-256
`c239f56b2f63f58c6a77edb4a97e3ca06a03ce351bb83f6fe655bcb013354053`.
The original uncompressed TIFF embeds the same bytes. The profile rebuilt
from [the issue XML](https://github.com/InternationalColorConsortium/iccDEV/issues/3217)
has a different A2B0 layout but the same transform. The MacBook Pro display
profiles used for locale checks are separate controls.

With the repository's `matlab` directory on the MATLAB path, run the
independent calculation on either ICC file. It needs no MEX or CMM.

```matlab
profile_path = fullfile(pwd, 'lynx-3217.icc');
metrics = iccdev.qa.check_hdr_carrier_3217(profile_path)
metrics.smoothness
```

The calculation uses tag-relative stage offsets and a 9 × 9 × 9 RGB grid.
It interpolates 1,024-entry A curves and a blue-fastest 13 × 13 × 13 CLUT,
then applies the forward matrix. The reverse path uses its own matrix,
type 1 M curves, an identity CLUT and sampled A curves. Unsigned 16-bit
samples use a divisor of 65535 and signed fixed-point coefficients use 65536.
Both matrices clip their output to [0, 1] before the following curves, as
required by [ICC.1:2022 §§10.12.5 and 10.13.3](https://www.color.org/specifications/ICC.1-2022-05.pdf#page=73).
The type 1 equation is in [§10.18, Table 68](https://www.color.org/specifications/ICC.1-2022-05.pdf#page=85).
This evaluates the static LUTs. It does not apply the private gain map.

| MATLAB double precision, 729 samples | Mean CIEDE2000 | Maximum CIEDE2000 |
| --- | ---: | ---: |
| First round trip | 50.831421 | 70.667666 |
| Second round trip | 15.555776 | 20.375554 |

Q1 is `FAIL`. The CLI therefore returns 1 with a complete JSON report.
The MATLAB audit checks the reported failures before accepting that status.
With the MEX, the platform's native-process runtime, native tools and `matlab/tests` on the appropriate paths,
run `test_pawg_q1(profile_path)` to compare all four unrounded Q1 metrics
within 0.0001. Calling `test_pawg_q1()` retains the offline sRGB control.

Q3 measures the neutral ramp and each RGB axis with the other channels
at 0.5. Each ramp contributes 64 steps. The 256 steps average 2.1610
CIEDE2000 and peak at 14.8148. The largest change between successive steps
on one ramp is 13.7373, above the PAWG curvature warning threshold of 8.
The native report gives `WARN` with zero detected discontinuities.

## Validation

Run the MATLAB/MEX suite and local stress checks:

```matlab
repo_root = fileparts(fileparts(which('build_mex')));
addpath(fullfile(repo_root, 'matlab'));
addpath(fullfile(repo_root, 'matlab', 'tests'));
run_local_qa();
test_plot();
```

For interactive demonstrations, run the examples separately:

```matlab
run(fullfile(repo_root, 'matlab', 'examples', 'read_profile.m'));
run(fullfile(repo_root, 'matlab', 'examples', 'color_transform.m'));
run(fullfile(repo_root, 'matlab', 'examples', 'gamma_curve.m'));
run(fullfile(repo_root, 'matlab', 'examples', 'ciede2000.m'));
```

Reproduce the spectral-viewing luminance calculations from issue #1811
without a C++ build or MEX gateway:

```matlab
repo_root = fileparts(fileparts(which('build_mex')));
addpath(fullfile(repo_root, 'matlab'));
addpath(fullfile(repo_root, 'matlab', 'tests'));
test_luminance_normalization();
run(fullfile(repo_root, 'matlab', 'examples', ...
  'luminance_normalization.m'));
```

This check reads the `sRGB_D65_MAT` fixtures authored at Y=1, 300, and
500 cd/m^2, verifies that dividing each XYZ triple by Y produces the same
D65 chromaticity, and records the single-precision behavior of the absolute
`0.01` warning window around Y=1.

Interpret the layers separately:

- `test_luminance_normalization` confirms the checked-in XML values and
  independently reproduces their double- and single-precision calculations.
- Run the native command line tool on the same profile when comparing its
  validation status and diagnostic wording.

## macOS deployment target

`build_mex` reads a nonempty `CMAKE_OSX_DEPLOYMENT_TARGET` from the selected
build's `CMakeCache.txt` and passes it to both the MEX compiler and linker.
The macOS MATLAB CI and rolling-release builds explicitly target macOS 15.0,
matching the existing native library minimum on their macOS 15 runners.
MATLAB R2023b remains the prebuilt MATLAB compatibility floor.

For a different macOS minimum, configure `CMAKE_OSX_DEPLOYMENT_TARGET`
before building the ICC library and use dependencies compatible with that
minimum. An absent or empty cache value leaves MATLAB's defaults in effect.

## Profile fields and display white point

`test_profile_fields(getenv('ICCDEV_BUILD_DIR'))` uses the current build's
`iccFromXml` and `iccDumpProfile`. It imports the four rendering intents,
reads bytes 64–79 in big-endian order, and compares the intent and illuminant
with the MEX header. It checks the native diagnostics for invalid unsigned
intents and flags at bits 15, 16 and 31.

[ICC.1:2022](https://www.color.org/specifications/ICC.1-2022-05.pdf)
sections 4.6, 7.2.16 and 9.2.36 require a v4 display's `wtpt` to represent
D50 rounded to four decimals. MATLAB locates the tag in the binary table
and checks both ends of each interval and the adjacent values. The accepted
15.16 integers are 63187–63193 for X, 65533–65539 for Y and 54058–54063
for Z. The test changes temporary copies and leaves the header illuminant
unchanged.

## ICC.2 D50 classification

[ICC.2:2023](https://github.com/xsscx/research/blob/main/docs/iccDEV/specifications/ICC.2-2023.pdf)
section 7.2.18, printed pages 24–25, permits close D50 approximations and
explicitly gives Z=0.8251 as an example. Issue
[#3269](https://github.com/InternationalColorConsortium/iccDEV/issues/3269)
aligns the v5 PCC fallback with the header validator through
`icIsIllumD50Approx`.

The shared check retains the existing per-component difference strictly less
than 0.0004 from (0.9642, 1, 0.8249). This threshold is library compatibility
policy. The specification does not prescribe a numerical tolerance.

Without `svcn`, an accepted v5 D50 approximation reports illuminant D50,
the CIE 1931 two-degree observer, and CCT 5000 K. An explicit `svcn` retains
precedence. The v2/v4 PCC fallback and the strict `icIsIllumD50` helper used
by v4 display media-white validation retain their existing behavior.

The `iccdev.v5-d50-pcc` binary CTest exercises these APIs with eight header
cases, including the permitted approximation and a D65 header with `svcn`.
It checks header status, all three PCC getters, and both D50 predicates.
The independent MATLAB calculation uses the encoded values rather than
assuming that the authored decimal is represented exactly:

```matlab
xyz = [0.9642 1 0.8249; 0.9642 1 0.8251; 0.9645 1 0.8249];
encoded = floor(xyz * 65536 + 0.5);
decoded = encoded / 65536;
approximate = all(abs(single(decoded) - single([0.9642 1 0.8249])) ...
  < single(0.0004), 2);
strict = all(round(decoded, 4) == [0.9642 1 0.8249], 2);
assert(isequal(encoded, [63190 65536 54061; ...
  63190 65536 54074; 63209 65536 54061]));
assert(isequal(approximate, logical([1; 1; 1])));
assert(isequal(strict, logical([1; 0; 0])));
```

Run the native binary directly before using its CSV output for a MATLAB
comparison. A successful cross-check must match the quantized XYZ values,
classification, observer and CCT from that output.

## Spectral Colorimetry Cross-Check

Issue
[#1475](https://github.com/InternationalColorConsortium/iccDEV/issues/1475)
distinguishes the legacy 5 nm observer/illuminant direct-sum path from the
registry-aligned weighting tables exposed by `IccColorimetry`.

Run the independent MATLAB calculation:

```matlab
test_colorimetry_issue_1475();
run(fullfile('matlab', 'examples', 'colorimetry_issue_1475.m'));
```

The check reads the checked-in C++ table values and evaluates a perfect
diffuser under D50 with the CIE 1931 2-degree observer:

```text
legacy 5 nm direct sum: X=0.964245566 Y=1.000000000 Z=0.824679094
registry 10 nm table:   X=0.964240837 Y=1.000000000 Z=0.825128117
legacy at 10 nm:        X=0.963956086 Y=1.000000000 Z=0.824057353
canonical CIE 15:       X=0.964220000 Y=1.000000000 Z=0.825210000
ICC PCS icD50XYZ:       X=0.964200000 Y=1.000000000 Z=0.824900000
legacy - registry:      dX=+0.000004728 dY~0 dZ=-0.000449023
legacy - canonical:     dX=+0.000025566 dY=0  dZ=-0.000530906
registry - canonical:   dX=+0.000020837 dY~0 dZ=-0.000081883
legacy - ICC PCS:       dX=+0.000045566 dY=0  dZ=-0.000220906
registry - ICC PCS:     dX=+0.000040837 dY~0 dZ=+0.000228117
```

### Reading the difference

The legacy and registry paths differ in three ways at once -- reduction method,
sample grid, and the underlying illuminant data -- so the `-0.000449` gap cannot
be attributed to any one of them without holding the others fixed. Two of the
three are controlled:

- **Reduction method is not the cause.** Prior same-grid native comparisons
  found DirectSum, Weighting, and SpragueTo1nm within `1e-6`, far inside the
  `4.5e-4` gap. Driving `CIccColorimetricCalculator` with the real D50 SPD
  and 1931 CMFs, the three methods returned the same `XYZ` to the
  last bit -- measured spread `0.000e+00`. A weighting table is not
  intrinsically closer to CIE than a direct sum is.
- **Sample grid is not the cause either, and has the wrong sign.** Re-summing the
  same legacy data on the 10 nm subgrid gives `Z=0.824057353`, moving `Z` by
  `-0.000622` -- larger than the gap and in the opposite direction. The MATLAB
  check computes this as `grid_effect` and asserts both properties.

What remains is the data. This is consistent with the #1475 finding that all ten
registry weighting tables match the published registry values exactly while
iccDEV's own 5 nm D50 SPD (`icKnownIllums`, inherited in `889db62b`) is the
divergent object.

Which path is "closer" is therefore a choice of reference rather than a measure
of accuracy. The prior native comparison used **two** references: the registry
tables against CIE 15 (`0.96422 / 0.82521`) and the legacy path against the
ICC PCS illuminant `icD50XYZ` (`0.9642 / 0.8249`) with an
explicit note that the 5 nm tables sit ~5e-4 low on Z. Against CIE 15 the
registry table is closer; against the ICC PCS white the legacy path is closer.
The MATLAB check asserts both directions so neither reading can be quoted alone.

Scope note: the registry tables are reachable through `IccColorimetry`, but
`CIccColorimetricCalculator` is currently referenced only by that regression
test -- no CMM or command-line path consumes it. The registry-aligned reduction
is an available primitive, not a change to what the library computes today.

Issue
[#1451](https://github.com/InternationalColorConsortium/iccDEV/issues/1451)
is downstream of this capability. The registry reduction primitive exists, but
`iccPawgReport` still maps only measured Lab or XYZ columns; spectral-only
characterization data needs a separate ingestion and reduction integration.

Expected coverage includes profile open/read/header checks, CMM pipeline and
bulk apply, per-thread apply handles, parent-close invalidation, native handle
lifecycle checks, single-precision input, missing-profile errors, finite output,
and self-transform accuracy. The gamma example also parses the checked-in
`curveType` fixture independently of IccProfLib and verifies the encoding math
from issue
[#815](https://github.com/InternationalColorConsortium/iccDEV/issues/815).

## Narrow-range ColorSpace fallbacks

The three `Testing/ColorSpace/HDR/*-Narrow` profiles use static SDR
approximations under the [ICC.1 HDR amendment §8.7.1.2](https://media.color.org/ICC.1_amendment_HDR_Profiles.pdf#page=7).
The exponents below describe these fallbacks only. They do not implement
the PQ or HLG transfer functions signalled by `cicp`.

[ICC.1:2022 §§4.6 and 10.18, Table 68](https://www.color.org/specifications/ICC.1-2022-05.pdf#page=85)
defines the signed fixed-point coefficients and type 1 cutoff. For each
exponent, MATLAB can evaluate the entire 16-bit domain independently.

```matlab
k = 0:65535;
for g = [2 2.4]
    p = round(65536 * [g 65535/56064 -4096/56064]) / 65536;
    y = max(0,p(2)*(k/65535) + p(3)).^p(1);
    reference = (max(0,k-4096)/56064).^g;
    disp([y(4097) y(60161) max(abs(y-reference)) min(diff(y))])
end
```

The encoded slope and offset are 76607/65536 and -4788/65536. At the
former type 4 breakpoint 1/16 the power base was -2^-20. Type 1 starts
the power branch at 4788/76607 and retains above-white excursions.
Reading the big-endian `A2B0` M curves in MATLAB R2026b confirmed these
coefficients in all three channels. Both sweeps were finite and monotonic.

| Fallback | At code 4096 | At code 60160 | Maximum absolute error over all codes |
| --- | ---: | ---: | ---: |
| HLG, exponent 2 | 2.596e-14 | 0.999997104 | 3.513e-6 |
| PQ, exponent 2.4 | 4.980e-17 | 0.999996524 | 5.069e-6 |

Check the matrices in each direction separately. For forward matrix `A`,
reverse matrix `B` and D50 `w = [0.9642;1;0.8249]`, Table 11 gives
`A*ones(3,1)*y(60161)*65535/32768` for white XYZ and
`B*w*32768/65535` for the reverse linear RGB. The largest component
errors across these profiles were below 1.88e-5 against D50 and 3.22e-6
against unit RGB. Inverting the rounded forward matrix can improve a
self-transform while increasing the independent reverse white error.

## curveType Gamma Cross-Check

ICC.1:2022 section 4.9 defines `u8Fixed8Number` as an unsigned 16-bit value
with eight fractional bits. Section 10.6 defines a one-entry `curveType` value
as a gamma exponent in `y = x^gamma`, not an inverse exponent.

The regression profile `.github/ci/regression/gamma-2.20703125.icc` stores the
integer value 565 in each of `rTRC`, `gTRC`, and `bTRC`. MATLAB checks both
equivalent calculations:

```text
encoded gamma:          565 / 256 = 2.20703125          (exact)
normalized storage:     single(565 / 65535)             = 0.00862134713679552
library reconstruction: stored * 65535 / 256            = 2.2070311898824
```

The reconstruction is close to the encoded value but not equal to it, and that
is the point of the check. `IccProfLib` keeps the normalized value in an
`icFloatNumber`, so rounding `565 / 65535` into a 24-bit significand costs a
relative error of up to `2^-24`, which the exact ratio `65535 / 256` carries
straight through. The bound is therefore `gamma * 2^-24` -- `1.32e-07` here --
and the observed error is `6.01e-08`. Modelling this step in double precision
instead would make the comparison succeed with an error of exactly zero no
matter what the library did.

The error is proportional to the gamma, so it is not the same across the
corpus: `gamma-2.3984375.icc` sits at `1.19e-07`, nearly twice as far out. What
must hold for every fixture is that the reconstructed value still rounds back
to the stored integer, which is what `iccFromJson` relies on.

This independently exercises the reconstruction corrected by PR
[#808](https://github.com/InternationalColorConsortium/iccDEV/pull/808). The
native JSON tools can check the same four `gamma-*.icc` fixtures. Run the MATLAB layer
directly with:

```matlab
results = run_gamma_qa();
```

## Rebuild Loop

After changing C++ gateway or IccProfLib code:

```matlab
clear classes
clear mex
repo_root = fileparts(fileparts(which('build_mex')));
build_mex('BuildDir', fullfile(repo_root, 'msvc'));
run_local_qa();
```

Close all `IccProfile`, `IccCmm`, and `IccApply` objects before `clear mex`.

## WSL2 Boundary

WSL2 is useful for Linux builds, sanitizer testing, profile generation, and
Octave compatibility. A Linux `.mex`, `.oct`, static library, or shared library
cannot be loaded by Windows MATLAB. Build the Windows MEX gateway with MATLAB's
configured MSVC compiler and Windows libraries.

## Docker Interoperability

MATLAB interoperates with the published Linux image through the Docker CLI and
profile files. It does not load Linux libraries into the Windows MATLAB
process.

Interactive MATLAB QA selects the published `latest` tag by default. Each
`run_docker_qa` invocation pulls that mutable tag once, resolves it to a
repository digest, and executes the digest so both validation commands use the
same image:

```powershell
docker pull ghcr.io/internationalcolorconsortium/iccdev:latest
```

The manual `ci-matlab.yml` Docker job uses the same `latest` tag, so it needs
no digest maintenance. Its pull step resolves the tag once, passes that digest
to MATLAB, and records it in the job summary; the job log also prints the
source revision and image ID. Pass that digest to `run_docker_qa` to reproduce
a hosted run exactly.

Run the MATLAB validation:

```matlab
result = run_docker_qa();
disp(result.resolvedImage);
disp(result.sourceRevision);
disp(result.imageId);
```

If Windows MATLAB Desktop does not inherit the Docker CLI directory,
right-click **Run** on `add_docker_path.m` in the MATLAB folder, or run:

```matlab
add_docker_path();
[status, output] = system('docker version');
disp(output);
assert(status == 0, 'Start Docker Desktop with Linux containers and retry docker version.');

run_docker_qa();
```

The default checks `%LOCALAPPDATA%\Programs\DockerDesktop\resources\bin`
first, then `%ProgramFiles%\Docker\Docker\resources\bin`, and selects only
a directory containing `docker.exe`. For a custom installation or another OS:

```matlab
docker_cli_directory = uigetdir('', 'Select the directory containing the Docker CLI');
assert(~isequal(docker_cli_directory, 0), 'Docker CLI directory selection was cancelled.');
add_docker_path(docker_cli_directory);
```

Repeat the verification and QA commands above after selecting the directory.
Errors include copy/paste-ready default and custom-location commands plus
Docker Desktop startup and verification instructions. The selected directory
must contain `docker.exe` on Windows or `docker` elsewhere. The helper updates
only the current MATLAB process and does not run Docker or QA automatically.
The Docker-only check covers a Docker group skipped by an earlier suite run.

`iccdev.docker_validate` mounts only the selected profile file read-only,
disables container networking, drops Linux capabilities, enables
`no-new-privileges`, limits CPU, memory, and process count, and runs only fixed
`iccDumpProfile` and
`iccRoundTrip` commands. Image references are limited to the official
`ghcr.io/internationalcolorconsortium/iccdev` repository and may use a tag or
an immutable SHA-256 digest. The returned `image` is the requested selector,
`resolvedImage` is the immutable reference actually executed, and
`sourceRevision` is the image's OCI source-revision label. Direct calls to
`iccdev.docker_validate` resolve a locally available selector before execution;
pass `'Pull', true` when a mutable tag must first be refreshed.

The output contract is recorded in
`matlab/tests/fixtures/docker_expected.txt`. Interactive local QA refreshes the
published `latest` tag and pins that invocation to its resolved digest. Hosted
CI resolves `latest` once in its pull step and passes that digest to MATLAB.

## Troubleshooting

| Symptom | Check |
|---------|-------|
| `Undefined function 'icc_mex'` | Build the MEX gateway and add `matlab/`, not `+iccdev/private`, to the path. |
| Unresolved `deflate` or `inflate` symbols | Confirm `ICC_USE_ZLIB` in `CMakeCache.txt` and rebuild with the updated `build_mex.m`. |
| MEX load reports a missing DLL | Confirm the required vcpkg runtime DLL is beside `icc_mex.mexw64`. |
| Docker is unavailable | Start Docker Desktop and run `docker version`. |
| Docker image is unavailable | Pull the official image or pass its pinned digest with the `Image` option. |
| Only Debug libraries are found | Build `IccProfLib2-static` with `--config Release`. |
| CMM tests skip | Generate or copy compatible profiles into `Testing/Display`. |
| Stale behavior after rebuild | Close handles, run `clear classes`, run `clear mex`, then rebuild. |

A MATLAB installer message saying `Path too long, cannot update path
environment value` records a failed OS PATH registration step. It does not
identify the cause of a later `mex` or `run_ci_qa` failure. Launch MATLAB via
its discovered executable path and check the selected compiler and first
MATLAB error before changing `PATH`; replacing the entire `PATH` can also hide
Visual Studio and vcpkg tools.

## QA Checklist

- [ ] MATLAB detects a supported C++ compiler.
- [ ] `IccProfLib2-static` builds in Release mode.
- [ ] `build_mex` completes without unresolved dependencies.
- [ ] `run_ci_qa` passes without skipped CMM tests, including its PAWG Q1, gamma, issue #1475, HEIF, plot, and two example checks.
- [ ] Relevant native command line tool and MATLAB PAWG Q1 results agree.
- [ ] Its Docker group passes when Docker is available; `run_docker_qa` covers any earlier Docker skip after the CLI path is fixed.
- [ ] Rebuild works after `clear classes` and `clear mex`.
- [ ] Modified `.m` and Markdown files remain ASCII.

## Destination black point compensation

For issue #3257, run this command from the checkout root with the Release
tools on PATH. The existing CMYK fixture matches the profile built from
`Testing/V2/v2CmykLut16.xml`. Both profiles use relative colorimetric intent
with BPC (41) and tetrahedral interpolation (1).

```text
iccApplyNamedCmm Testing/JsonCli/cli-float.txt 3:10 1 Testing/sRGB_v4_ICC_preference.icc 41 .github/ci/test-data/issue-3144-specsep-cmyk/profile.icc 41
```

With the rebuilt MEX and `matlab` and `matlab/tests` on the MATLAB path, run
`test_destination_bpc()`. Both `run_local_qa()` and `run_ci_qa()` include it.
The test checks three RGB rows against the CMYK values obtained with the
zero root of the near-linear destination fit. Its absolute tolerance of
`1e-6` allows for floating-point rounding while detecting the original
`8.76e-6` shift in the yellow channel for red.

<a href="https://github.com/xsscx/research/blob/main/docs/iccDEV/specifications/ICC.2-2023.pdf">ICC.2:2023, A.1.9</a>
identifies BPC as a colorimetric PCS operation and refers to ISO 18619.
The sample values and tolerance are specific to this iccDEV regression.
For media white scaling, see
<a href="https://github.com/xsscx/research/blob/main/docs/iccDEV/specifications/ICC.1-2022-05.pdf">ICC.1:2022, 6.3.2.2, equations (1) to (6)</a>.

## Hosted Workflow

`.github/workflows/ci-matlab.yml` runs only by manual dispatch. It uses read-only
permissions, trusted-base sanitizer helpers, SHA-pinned actions, a focused
dependency-free MATLAB calculation stage and a container job that validates the
resolved digest of `latest`.
Windows caches the pinned vcpkg export and verifies its SHA-256 before
extraction, including on cache hits. Windows, Linux and macOS run the
native BPC command, the MEX regression and the MATLAB/native Q1 comparison.
The workflow uploads no release artifacts. Dispatch it explicitly for MATLAB, MEX, or container
interoperability validation; it does not consume runners for ordinary PR or
rebase events.

`.github/workflows/ci-latest-release.yml` builds the three shipped MEX
variants with MATLAB R2023b. Linux release jobs use x86_64 MATLAB. The macOS
release job pins Apple Silicon `macos-15` because the R2023b MEX link fails
on macOS 26. The 240-minute execution timeout covers Python wheels, the
desktop build with MATLAB QA, and Apple mobile cores on the same host.
GitHub handles runner assignment separately.
Each platform runs the MATLAB checks and examples from its staged bundle
before artifact upload, and the release packaging job verifies the expected
MEX extension and support files after artifact download.
