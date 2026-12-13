# Debug MATLAB MEX Bindings

Use this prompt when the iccDEV MATLAB gateway fails to build, load, or produce
correct profile or transform results.

1. Read `docs/matlab-bindings.md`,
   `.github/instructions/matlab-mex.instructions.md`, and
   `.github/skills/matlab-bindings-test/SKILL.md`.
2. Report the MATLAB release, `mexext`, selected C++ compiler, OS/architecture,
   current branch, and dirty files before changing anything. For prebuilt
   release gateways, expect `mexw64` on Windows x64, `mexa64` on Linux x86_64,
   and `mexmaca64` on Apple Silicon macOS; those bundles are built/tested with
   MATLAB R2023b. Confirm the selected compiler is Microsoft Visual C++ 2022
   before using the documented VS 2022 generator.
   Derive the repository root with `git rev-parse --show-toplevel` and discover
   MATLAB, Visual Studio, and vcpkg as documented in
   `docs/matlab-bindings.md`; use `repo\msvc` as the Windows build root and do
   not copy local absolute paths into fixes. Windows commands must be
   PowerShell. Use MATLAB `setenv` inside MATLAB; never present shell `export`
   as MATLAB or Windows syntax.
3. Inspect the selected CMake build's configuration, library configuration,
   `ICC_USE_ZLIB`, and vcpkg triplet. Confirm the minimum Release build includes
   `IccProfLib2-static`, `IccJSON2-static`, `iccToJson`, `iccFromJson`,
   `iccHeifDump`, `iccProfilePlot`, and `iccPawgReport`, then verify
   `$Build\bin\Release\iccToJson.exe`, `iccFromJson.exe`, and
   `iccPawgReport.exe` exist before running `run_local_qa()`.
4. Record the literal failed command and first MATLAB error before diagnosing
   the cause. For a test failure, check the existing private MEX, selected
   build directory, Java, and required Release tools, then reproduce the
   affected MATLAB entry point without rebuilding. Do not infer a compiler
   failure from `PATH` length or an installer log. If required artifacts are
   missing or stale, or relevant source changed, rebuild with:

   ```powershell
   $Repo = (git rev-parse --show-toplevel).Trim()
   $Build = Join-Path $Repo 'msvc'
   # Discover $CmakeExe and $CtestExe as documented in docs/matlab-bindings.md.
   & $CmakeExe --build $Build --config Release `
     --target IccProfLib2-static IccJSON2-static iccToJson iccFromJson `
       iccHeifDump iccProfilePlot iccPawgReport `
       iccPawgQ1QualityContractTest -- /m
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
   foreach ($RequiredTool in @(
     (Join-Path $Build 'bin\Release\iccToJson.exe'),
     (Join-Path $Build 'bin\Release\iccFromJson.exe'),
     (Join-Path $Build 'bin\Release\iccHeifDump.exe'),
     (Join-Path $Build 'bin\Release\iccProfilePlot.exe'),
     (Join-Path $Build 'bin\Release\iccPawgReport.exe')
   )) {
     if (-not (Test-Path $RequiredTool -PathType Leaf)) {
       throw "Required MATLAB QA tool was not built: $RequiredTool"
     }
   }
   $env:ICCDEV_BUILD_DIR = $Build
   $env:ICCDEV_REPO_ROOT = $Repo
   & $MatlabExe -batch "repo_root=getenv('ICCDEV_REPO_ROOT'); cd(repo_root); addpath(fullfile(repo_root, 'matlab')); build_mex()"
   ```

5. Classify the failure:

   - compiler configuration
   - prebuilt MEX platform/architecture mismatch or unsupported MEX extension
   - Release/Debug mismatch
   - missing static dependency or runtime DLL
   - package/private path misuse
   - `test_plot()` started before `iccProfilePlot` was built
   - missing or stale `iccProfilePlot` executable
   - missing or stale `iccPawgReport` executable, missing structured Q1 metrics,
     or malformed Q1 JSON
   - PAWG Q1 sample-budget rejection or model/metric disagreement
   - invalid visualization JSON or MATLAB graph rendering
   - missing `iccToJson`/`iccFromJson`, non-byte-exact ICC.1/v4 or ICC.2/v5
     JSON round trips, invalid profile structure or Profile ID
   - missing `iccHeifDump`, HEIF wrapper input rejection, or carrier report
     failure
   - `lutType` values 11 through 13 rejected by the MEX argument gate, or
     values above `icXformLutMaximum` accepted
   - stale loaded MEX
   - missing generated profiles
   - CMM input shape or lifecycle error
   - missing-argument errors that omit the correct constructor or function
     example
   - issue #1811 fixture normalization or float-window mismatch
   - disagreement between the MATLAB model and native `CheckLuminance`
   - issue #1475 source-table parsing or legacy/registry D50 disagreement
   - disagreement between the MATLAB issue #1475 model and
     `iccdev.colorimetry-methods`
   - issue #1475 direct-sum or TN-06 weighting-control disagreement
   - Docker daemon, image, mount, or output-contract error

6. For luminance normalization failures, separate the two validation layers:

   ```matlab
   test_luminance_normalization();
   run('matlab/examples/luminance_normalization.m');
   ```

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

   The MATLAB layer reads the XML fixtures and models single-precision
   arithmetic. The native layer is authoritative for
   `CIccInfo::CheckLuminance` status and message behavior.
7. For curveType gamma failures, the same split applies:

   ```matlab
   run_gamma_qa();
   run('matlab/examples/gamma_curve.m');
   ```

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
   & $CtestExe @NativeTestArgs
   ```

   Confirm the issue #815 fixture decodes raw u8Fixed8 value 565 as gamma
   2.20703125. The MATLAB layer decodes the bytes independently; the native
   CTest is authoritative for what `Describe()` prints and what `ToJson()`
   emits.
8. For issue #1475 or TN-06 colorimetry failures, run both
   `test_colorimetry_issue_1475` and `iccdev.colorimetry-methods`. Distinguish
   direct 10 nm decimation from a complete 10 nm weighting operator derived
   from the same 5 nm data. The weighting control must preserve a perfect
   diffuser; do not generalize that white-point result to non-flat spectra.
   On Windows, use PowerShell, set `$Build = Join-Path $Repo 'msvc'`, build
   `iccColorimetryMethodsTest`, and run:

   ```matlab
   test_colorimetry_issue_1475();
   run(fullfile(repo_root, 'matlab', 'examples', ...
     'colorimetry_issue_1475.m'));
   ```

   ```powershell
   & $CmakeExe --build $Build --config Release --target iccColorimetryMethodsTest
   & $CtestExe --test-dir $Build -C Release `
     -R '^iccdev\.colorimetry-methods$' `
     --output-on-failure --no-tests=error
   ```

   Preserve `IccProfLib/IccTagBasic.cpp` and
   `IccProfLib/IccColorimetry.cpp` in release artifacts because the MATLAB
   model parses those checked-in tables directly.
   Never present shell `export` as MATLAB or Windows syntax. Use MATLAB
   `setenv` or PowerShell `$env:NAME = value`.
9. Fix the root cause and add the nearest MATLAB or native regression.
   PAWG Q1 changes must run both `test_pawg_q1` and
   `iccdev.pawg-q1-quality-contract`.
10. Before interactive MATLAB Desktop validation, derive `repo_root` from either
   the repository root or its `matlab` subdirectory, then add the package and
   tests using absolute paths. Do not assume `pwd` is the repository root.
11. Run `run_ci_qa()` once, unless it already ran during reproduction. It
    covers the MATLAB/MEX regressions, native HEIF wrapper, PAWG Q1, gamma
    fixture, plots, and the read-profile and transform examples. If Docker
    Desktop is running but MATLAB reports that `docker` is not recognized, call
    `add_docker_path(docker_cli_directory)` with a user-selected directory
    containing the Docker CLI, verify `system('docker version')`, then run
    `run_docker_qa()` to cover the skipped Docker group. Do not publish
    machine-specific installation paths; require zero skipped groups when Docker
    is available at the start of `run_ci_qa()`.
    Runnable smoke examples must use checked-in or generated `Testing/...`
    profiles, not `sRGB.icc`, `input.icc`, or `output.icc` placeholders.
    Bare public entry points that require arguments must fail with a stable
    `iccdev:*Required` identifier and a working invocation. Array-shape errors
    must explain row semantics and show runnable single and batch examples.
    Present visible interactive UI behavior before hidden automation variants,
    and show how to close figures created for noninteractive checks.
    Run `matlab/examples/spectral_tiff_assurance.m` separately for optional
    spectral TIFF checks, with `ICCDEV_BUILD_DIR` pointing to a Release build
    of the same checkout. Check that this build's `iccSpecSepToTiff --help`
    lists `--split`; an older tool from another build tree cannot run the
    assurance script. `matlab/examples/spectral_viewer.m` requires an
    R2025a+ desktop and the Hyperspectral Imaging Library add-on; its manual
    viewer inspection is outside `run_ci_qa`. Supplied wavelengths and false
    color do not prove TIFF wavelength metadata or an ICC transform.
12. Preserve unrelated generated files and report exact validation results.
13. Review staged and untracked files for credentials, licenses, tokens,
    personal data, and local MATLAB Project metadata before any push.
