# Building iccDEV

iccDEV requires C++17, CMake 3.23 or newer, and the image/XML/JSON dependencies
listed below. Maintainer-level sanitizer, Docker, and CMake policy details live in
`.github/instructions/build-system.instructions.md`.

## Compiler Requirements

| Compiler | Minimum | Recommended for full diagnostics |
|----------|---------|----------------------------------|
| GCC | 11 | 15+ |
| Clang | 10 | 14+ |
| MSVC | VS 2022 17.0 | VS 2022 17.10+ |

On Linux, `IccProfLibConf.h` selects byte order from the compiler's target
macros. Cross-builds use the target architecture's byte order. Compilation
stops if the target byte order cannot be determined.

## Dependencies

| Platform | Packages |
|----------|----------|
| Ubuntu | `libheif-dev libpng-dev libjpeg-dev libtiff-dev libxml2-dev zlib1g-dev libwxgtk3.2-dev libwxgtk-media3.2-dev libwxgtk-webview3.2-dev wx-common wx3.2-headers nlohmann-json3-dev cmake make ninja-build` |
| macOS | `libheif libpng jpeg-turbo libtiff libxml2 zlib wxwidgets nlohmann-json` |
| Windows | MSVC 2022 or 2026 with vcpkg-managed `libheif`, `libpng`, `libjpeg-turbo`, `libtiff`, `libxml2`, `zlib`, `wxwidgets`, `nlohmann-json` |

These are full development environments, not direct dependencies of every
tool. `iccJpegDump` parses JPEG markers itself; native CMake no longer searches
for or links libjpeg for that tool. JPEG libraries remain in these recipes and
the vcpkg manifests for dependency builds, including JPEG-capable libtiff. The
WebAssembly workflows build libjpeg for libtiff and supply its archive during
linking; the staged WebAssembly package also includes `IccJpegDump`.

Thread support is provided by the platform C/C++ runtime and CMake's
`Threads::Threads` imported target; no separate Ubuntu package is required.
Maintainer sanitizer/regression containers add pinned CI-only packages such as
current Clang/LLVM runtimes, GCC, AFL++, `libssl-dev`, and GNU `time`.

Windows examples include both `cmd.exe` and PowerShell forms where shell syntax
differs. If CMake reports `No such preset`, check the current revision
with `(cd Build/Cmake && cmake --list-presets)` in a Unix shell. On Windows,
run `cmake --list-presets` from `Build/Cmake`. Choose an available preset
or use the matching configure options for that revision.

Visual Studio presets use vcpkg through `VCPKG_ROOT`. For the Visual Studio
Community system vcpkg layout, set `VCPKG_ROOT` to
`C:\Program Files\Microsoft Visual Studio\2022\Community\VC\vcpkg`, or pass
`-DCMAKE_TOOLCHAIN_FILE=C:/Program Files/Microsoft Visual Studio/2022/Community/VC/vcpkg/scripts/buildsystems/vcpkg.cmake`
on the configure command line.

## Packed GPU builds

Run `cd Build/Cmake` from the repository root. Use the matching pair of commands
for your host. Each Release preset builds `iccApplyProfiles`, `iccApplyToLink`,
`iccRoundTrip`, and `iccFromXml` in `out/<preset>` under the repository root.

| Platform | Configure | Build |
|----------|-----------|-------|
| Windows x64, VS 2022 ClangCL and vcpkg | `cmake --preset vs2022-clangcl-x64-gpu` | `cmake --build --preset vs2022-clangcl-x64-gpu` |
| Apple Silicon, AppleClang and Ninja | `cmake --preset macos-clang-arm64-gpu` | `cmake --build --preset macos-clang-arm64-gpu` |
| Linux or WSL2, Clang and Ninja | `cmake --preset linux-clang-gpu` | `cmake --build --preset linux-clang-gpu` |

All three enable `iccApplyProfiles --gpu-packed` and `--cpu-packed`. Windows
uses the GPU driver's OpenCL runtime. macOS uses system OpenCL for TIFFs and
NEON for eight-output CPU interpolation. Linux and WSL2 use Clang 22 with
the NVPTX backend to build `sm_86` kernels and the NVIDIA driver to run them.
The CUDA Toolkit is optional. The `--gpu-grid` mode in `iccApplyToLink` and
`iccRoundTrip` is available on Windows and Linux/WSL2.

## Ubuntu

```bash
sudo apt install -y libheif-dev libpng-dev libjpeg-dev libtiff-dev libxml2-dev zlib1g-dev \
  libwxgtk3.2-dev libwxgtk-media3.2-dev libwxgtk-webview3.2-dev \
  wx-common wx3.2-headers nlohmann-json3-dev curl git make cmake \
  clang clang-tools build-essential ninja-build

git clone https://github.com/InternationalColorConsortium/iccDEV.git iccdev
cd iccdev
cmake --preset linux-clang -S Build/Cmake -B out/linux-clang
cmake --build out/linux-clang -j"$(nproc)"
```

## Maintainer static analysis

The reusable `ci-pr-lint` workflow uses cppcheck for broad diagnostics and
clang-tidy for stable core, memory-safety, and lifetime diagnostics across
`IccProfLib`, `IccXML`, `IccJSON`, `IccConnect`, and `Tools`. It creates
separate component reports plus a combined report.
Install the additional local tooling on Ubuntu:

```bash
sudo apt install -y clang-tools-22 clang-tidy-22 cppcheck
```

Run the same full-source lint configuration from the repository root:

```bash
LINT_BUILD=/tmp/iccdev-pr-lint-build
LINT_REPORTS=/tmp/iccdev-pr-lint-reports
cmake -S Build/Cmake -B "$LINT_BUILD" \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
  -DCMAKE_C_COMPILER=clang \
  -DCMAKE_CXX_COMPILER=clang++ \
  -DENABLE_TOOLS=ON \
  -DENABLE_TESTS=ON \
  -DENABLE_WXWIDGETS=OFF \
  -DICC_USE_ZLIB=ON \
  -DICCDEV_ENABLE_QA_FLAGS=ON \
  -DICCDEV_ENABLE_STRICT_WARNINGS=ON \
  -Wno-dev
cmake --build "$LINT_BUILD" --target IccProfLib2 --parallel "$(nproc)"
mkdir -p "$LINT_REPORTS"
find IccProfLib IccXML IccJSON IccConnect Tools -type f \
  \( -name '*.cpp' -o -name '*.cxx' -o -name '*.cc' -o -name '*.c' \
     -o -name '*.h' -o -name '*.hpp' -o -name '*.hh' \) \
  -print0 | sort -z > "$LINT_REPORTS/changed_files.txt"
compiler_macros="$(clang++ -dM -E -x c++ /dev/null)"
cppcheck_compiler_defs=()
for macro in __BYTE_ORDER__ __ORDER_LITTLE_ENDIAN__ __ORDER_BIG_ENDIAN__; do
  value="$(awk -v name="$macro" '$2 == name { print $3 }' <<< "$compiler_macros")"
  test -n "$value"
  cppcheck_compiler_defs+=("-D${macro}=${value}")
done
for component in IccProfLib IccXML IccJSON IccConnect Tools; do
  grep -z -E "^${component}/" "$LINT_REPORTS/changed_files.txt" \
    | xargs -r -0 run-clang-tidy-22 -j "$(nproc)" -p "$LINT_BUILD" \
      -checks='-*,clang-analyzer-core.*,clang-analyzer-security.ArrayBound,clang-analyzer-cplusplus.NewDelete*,clang-analyzer-unix.Malloc' \
      > "$LINT_REPORTS/clang_tidy_${component}.txt" 2>&1 || true
  cppcheck --language=c++ --std=c++17 \
    --enable=warning,performance,portability,style \
    --suppress=missingIncludeSystem --suppress=unusedStructMember \
    --suppress=unknownMacro:Tools/wxWidget/wxProfileDump/wxProfileDump.cpp \
    -DICCPROFLIBVER='"cppcheck"' -DICFLOATSFX='"f"' \
    -DPNG_LIBPNG_VER_STRING='"cppcheck"' \
    "${cppcheck_compiler_defs[@]}" -j "$(nproc)" \
    --project="$LINT_BUILD/compile_commands.json" \
    --file-filter="*/${component}/*" \
    2> "$LINT_REPORTS/cppcheck_${component}.txt" || true
done
cat "$LINT_REPORTS"/clang_tidy_*.txt > "$LINT_REPORTS/clang_tidy.txt"
cat "$LINT_REPORTS"/cppcheck_*.txt > "$LINT_REPORTS/cppcheck.txt"
```

The full reports remain review artifacts. The workflow additionally fails on
cppcheck `error` diagnostics and high-signal clang analyzer families unless an
exact source-line fingerprint is documented in
`.github/ci/lint-reviewed-findings.json`. Every reviewed entry must retain a
rationale; a stale fingerprint also fails so the baseline cannot silently
outlive its source. Render the recent-issue detector matrix and apply the audit
locally with:

```bash
python3 .github/scripts/qa-detection-matrix.py \
  --input .github/ci/qa-detection-matrix.json --repo-root . \
  --markdown "$LINT_REPORTS/qa-detection-matrix.md"
python3 .github/scripts/audit-lint-findings.py \
  --cppcheck "$LINT_REPORTS/cppcheck.txt" \
  --clang-tidy "$LINT_REPORTS/clang_tidy.txt" --repo-root . \
  --baseline .github/ci/lint-reviewed-findings.json \
  --output-dir "$LINT_REPORTS/high-signal"
```

Review all remaining structured `file:line:column` diagnostics, prioritize
memory safety, input handling, and type-punning defects, and do not treat source
excerpts that merely contain the word `error:` as compiler errors.

## macOS

The macOS Clang and Xcode presets target Apple Silicon (`arm64`). Use an
Apple Silicon host for these builds; Intel macOS hosts are unsupported.

```bash
brew install nlohmann-json libxml2 zlib wxwidgets libtiff libpng jpeg-turbo
git clone https://github.com/InternationalColorConsortium/iccDEV.git iccdev
cd iccdev
cmake --preset macos-xcode -S Build/Cmake -B out/macos-xcode
cmake --build out/macos-xcode --config Release -j"$(sysctl -n hw.ncpu)"
```

Always provide `-S Build/Cmake` and an isolated `-B out/macos-xcode`
directory. Configuring in the repository root is rejected to keep generated
Xcode files out of the source tree.

To open the generated project:

```bash
open out/macos-xcode/RefIccMAX.xcodeproj
```

`Build/XCode/BuildAll.sh` wraps this same configure/build sequence and can be
invoked from any working directory. It replaces the legacy per-tool Xcode
projects and source-tree copies; executables remain under the build directory,
not in `Testing/`. Pass CMake configure options as arguments, or use
`ICCDEV_XCODE_BUILD_DIR`, `ICCDEV_XCODE_CONFIG`, and
`CMAKE_BUILD_PARALLEL_LEVEL` to select the output directory, configuration, and
job count. Relative build directories are resolved from the repository root.
For example:

```bash
ICCDEV_XCODE_CONFIG=Debug Build/XCode/BuildAll.sh -DENABLE_WXWIDGETS=OFF
```

This wrapper builds macOS, not iOS; use the mobile core presets and the
device smoke app below for an iPhone or iPad.

Xcode places CLI executables in `Tools/<tool>/<configuration>/`. Use
`ctest --test-dir out/macos-xcode -C Release` to select that configuration.
CTest automatically prepares a configuration-specific compatibility directory
for the shell-backed suites; no executable copies or manual path overrides
are needed. See <a href="https://github.com/InternationalColorConsortium/iccDEV/blob/master/docs/ctest.md">CTest Tool Suites</a> for the build and test commands.

For GuardMalloc/libgmalloc crash reproduction, use a non-sanitizer Debug build
and verify that the built Mach-O tools contain `LC_UUID`. Apple's dynamic loader
can abort before `main()` when `DYLD_INSERT_LIBRARIES=/usr/lib/libgmalloc.dylib`
is used with an executable that was linked without an `LC_UUID` load command.

```bash
(cd Build/Cmake && cmake --preset macos-clang-guard-malloc)
cmake --build out/macos-clang-guard-malloc --target iccToXml -j"$(sysctl -n hw.ncpu)"
cmake --build out/macos-clang-guard-malloc --target check-macos-guard-malloc

DYLD_INSERT_LIBRARIES=/usr/lib/libgmalloc.dylib \
MallocScribble=1 \
MallocPreScribble=1 \
MallocGuardEdges=1 \
MallocStackLogging=1 \
out/macos-clang-guard-malloc/Tools/IccToXml/iccToXml input.icc output.xml
```

Do not combine GuardMalloc with AddressSanitizer, ThreadSanitizer, or
MemorySanitizer. Use ASan/UBSan builds for sanitizer attribution and use
GuardMalloc separately when checking allocator-sensitive behavior.

## Apple mobile core libraries

iOS, tvOS, watchOS, and visionOS builds provide two static-library tiers. The
`apple-*-core` presets remain dependency-free and build `IccProfLib2-static`
only. The `apple-*-extended-core` presets add zlib-backed text tags, IccXML,
IccJSON, and IccConnect when the Apple SDK and host headers are available.
They still intentionally exclude command-line tools, CTest executables, image
libraries, and wxWidgets. Integrate the resulting archives into an app or
package matching device and simulator archives as an XCFramework.

These presets require Xcode on macOS. Extended presets additionally need
nlohmann-json CMake package metadata on the host; the Apple SDK supplies zlib
and LibXml2 for the mobile target. The device and simulator presets below use
arm64; change `CMAKE_OSX_ARCHITECTURES` for an Xcode-supported simulator
architecture when needed. watchOS devices use the platform's `arm64_32`
architecture.

```bash
cmake --preset apple-ios-device-core -S Build/Cmake
(cd Build/Cmake && cmake --build --preset apple-ios-device-core --parallel)

cmake --preset apple-ios-simulator-core -S Build/Cmake
(cd Build/Cmake && cmake --build --preset apple-ios-simulator-core --parallel)

cmake --preset apple-ios-simulator-extended-core -S Build/Cmake
(cd Build/Cmake && cmake --build --preset apple-ios-simulator-extended-core --parallel)
```

Equivalent `apple-tvos-*-core`, `apple-watchos-*-core`,
`apple-visionos-*-core`, and matching `*-extended-core` presets select the
corresponding device or simulator SDK. Set the app's minimum deployment target through
`CMAKE_OSX_DEPLOYMENT_TARGET`; iccDEV does not choose one on behalf of an app.
App code must use only sandbox-authorized file locations or streams. Native
Apple test hosts are the appropriate test mechanism for these targets; the
repository's command-line CTest suites remain macOS-host tools. The mobile app
reports this as a non-failing gap while exercising the library-backed
capabilities those tools depend on.

The `Apple mobile core libraries` workflow discovers installed Apple SDKs,
builds every matching minimal and extended mobile-core preset, and validates
the resulting archive and bounded Xcode CTest runtime layouts on standalone
manual dispatches.
Manual runs upload the static libraries, generated version headers, and build manifest as
`iccdev-apple-mobile-core`. The workflow also remains callable by trusted
workflow orchestration without uploading PR-controlled artifacts. Normal PR CI
runs the bounded Xcode CTest runtime-layout gate directly in the central PR
workflow. Hosted workflows do not run the long simulator matrix; use the
explicit local simulator commands below when that evidence is needed. Dispatch
`.github/workflows/ci-apple-mobile-core.yml` for a standalone archive build and
Xcode runtime-layout check.

The manual `ci-latest-release` workflow builds the Apple mobile-core artifact
without rerunning simulator or Xcode smoke tests. For an approved release, it
validates the SDK manifest and each built archive
and version header before publishing `iccdev-apple-mobile-core.zip`. SDKs absent
from the hosted runner are recorded as skips in the archive manifest.

### Run the core smoke app on an iPhone, iPad, or Apple Watch

`Build/AppleMobile` is a standalone Xcode consumer of the core's exported
CMake package. UIKit (iOS/iPadOS) and SwiftUI (watchOS) hosts share
Foundation-based tests; neither enables desktop tools or CTest on the device.
The app exercises the bundled RGB profile, memory and sandbox-file
serialization, truncated-header rejection, single/batch RGB transforms,
invalid-file rejection without accepting a platform/default RGB substitute,
analytic 3D CLUT interpolation with 3, 8, 15, and 16 output channels, and
extended JSON/XML/IccConnect checks when linked to an `apple-*-extended-core`
build. Its on-screen summary and `Documents/results.json` include non-failing
notes for mobile gaps such as desktop command-line tools, image-dependent tool
packaging, and external platform-profile substitution investigations that are
not part of the public iccDEV smoke app.

Use an unlocked, paired device with Developer Mode enabled and an Apple
Development signing identity in Xcode. A Developer ID Application certificate
cannot sign a mobile app. Set your team ID and the device identifier from
`xcrun devicectl list devices`; do not commit signing credentials, provisioning
profiles, device identifiers, or generated Xcode projects.
For a watch, also keep its paired iPhone available and confirm Xcode can connect
to the watch. Developer Mode alone does not establish the CoreDevice network
tunnel.

Run from the repository root, with `TEAM_ID` and `DEVICE_ID` set in your shell.
Set `RUN_TARGET` to `iphone`, `ipad`, `tv`, or `watch`; the default below
targets iPhone. The run target selects the matching Apple platform, Xcode
device family, bundle identifier, SDK, architecture, and core preset:

```bash
run_target="${RUN_TARGET:-iphone}"
case "$run_target" in
  iphone)
    platform=ios; system=iOS; sdk=iphoneos; arch=arm64; deployment=17.0
    bundle=org.color.iccdev.CoreSmoke ;;
  ipad)
    system=iOS; sdk=iphoneos; arch=arm64; deployment=17.0
    platform=ios; bundle=org.color.iccdev.CoreSmoke.ipad ;;
  tv)
    platform=tvos; system=tvOS; sdk=appletvos; arch=arm64; deployment=17.0
    bundle=org.color.iccdev.CoreSmoke.tv ;;
  watch)
    system=watchOS; sdk=watchos; arch=arm64_32; deployment=10.0
    platform=watchos; bundle=org.color.iccdev.CoreSmoke.watch ;;
  *) echo "Set RUN_TARGET to iphone, ipad, tv, or watch" >&2; exit 2 ;;
esac
core_preset="apple-${platform}-device-extended-core"
core="out/${core_preset}"
build="out/apple-${run_target}-device-smoke"
json_package_args=()
if [[ "$core_preset" == *-extended-core ]] && command -v brew >/dev/null 2>&1; then
  json_prefix="$(brew --prefix nlohmann-json 2>/dev/null || true)"
  if [[ -f "${json_prefix}/share/cmake/nlohmann_json/nlohmann_jsonConfig.cmake" ]]; then
    json_package_args+=("-Dnlohmann_json_DIR=${json_prefix}/share/cmake/nlohmann_json")
  fi
fi
cmake --preset "$core_preset" -S Build/Cmake \
  -DCMAKE_OSX_ARCHITECTURES="$arch" -DCMAKE_OSX_DEPLOYMENT_TARGET="$deployment"
cmake --build "$core" --parallel
cmake -S Build/AppleMobile -B "$build" -G Xcode \
  -DCMAKE_SYSTEM_NAME="$system" -DCMAKE_OSX_SYSROOT="$sdk" \
  -DCMAKE_OSX_ARCHITECTURES="$arch" -DCMAKE_OSX_DEPLOYMENT_TARGET="$deployment" \
  -DRefIccMAX_DIR="$PWD/$core" \
  -DICCDEV_APPLE_RUN_TARGET="$run_target" \
  -DICCDEV_APPLE_BUNDLE_IDENTIFIER="$bundle" \
  -DCMAKE_XCODE_ATTRIBUTE_DEVELOPMENT_TEAM="$TEAM_ID" \
  "${json_package_args[@]}"
xcodebuild -project "$build/IccDevCoreSmoke.xcodeproj" \
  -target IccDevCoreSmoke -configuration Release -sdk "$sdk" \
  -allowProvisioningUpdates -allowProvisioningDeviceRegistration build
xcrun devicectl device install app --device "$DEVICE_ID" \
  "$build/Release-${sdk}/IccDevCoreSmoke.app"
xcrun devicectl device process launch --device "$DEVICE_ID" \
  --console --terminate-existing --timeout 90 \
  --json-output "$build/device-launch.json" "$bundle" --exit-after-tests
jq -e '.info.outcome == "success" and .result.terminationResult.exitCode == 0' \
  "$build/device-launch.json"
xcrun devicectl device copy from --device "$DEVICE_ID" \
  --domain-type appDataContainer --domain-identifier "$bundle" \
  --source Documents/results.json --destination "$build/results.json"
jq -e '.passed == true and (.tests | length > 0) and all(.tests[]; .passed == true)' \
  "$build/results.json"
```

Require successful commands, `ICCDEV_DEVICE_TESTS PASS` in the console,
exit code zero in the current launch JSON, and a passing report copied from
that run. An installation or launch alone is not a test pass. A normal app
launch (without `--exit-after-tests`) leaves the report visible on the device.
This is a core smoke suite, not the desktop regression suite or a benchmark.
Set `core_preset="apple-${platform}-device-core"` to test the dependency-free
library tier instead.

Change `bundle` if your team needs a different app ID, and use the same ID in
the device commands. `ICCDEV_IOS_BUNDLE_IDENTIFIER` remains supported for iOS
when `ICCDEV_APPLE_BUNDLE_IDENTIFIER` is unset or empty. The deployment targets
above are specific to this sample; keep the core and app targets aligned.
Never link a device archive into a simulator app, even when both use arm64.
Use the simulator helper below to build and exercise matching simulator pairs.

### Run the simulator and Xcode CI gates locally

From the repository root on a Mac with Xcode, CMake, Ninja, `jq`, and
nlohmann-json available to CMake:

```bash
bash .github/scripts/iccdev-apple-simulator-smoke.sh ios
bash .github/scripts/iccdev-apple-simulator-smoke.sh ipad
bash .github/scripts/iccdev-apple-simulator-smoke.sh tvos
bash .github/scripts/iccdev-apple-simulator-smoke.sh watchos
bash .github/scripts/iccdev-xcode-ctest-smoke.sh
```

Each simulator command builds a matching core/app pair and creates a disposable
simulator. It requires a fresh passing report, then a missing-profile failure
control, followed by a restored passing run. Reports and console logs remain
under `out/apple-<platform>-simulator-smoke`; only the simulator created by the
command is shut down and deleted. No signing identity is needed. An unavailable
runtime fails with an installation command; set
`ICCDEV_APPLE_DOWNLOAD_RUNTIME=1` to permit Xcode to download it, as CI does.
The simulator helper uses `ICCDEV_APPLE_CORE_FLAVOR=extended` by default; set
`ICCDEV_APPLE_CORE_FLAVOR=minimal` to exercise the dependency-free core.

The Xcode command builds dependency-free Release and Debug test targets in
`out/xcode-ctest-smoke`, exercises the configuration-specific CTest runtime
layout, and requires freshly generated CLI output to catch skipped execution.
See <a href="https://github.com/InternationalColorConsortium/iccDEV/blob/master/docs/ctest.md">CTest tool suites</a> for broader desktop coverage.

### Manual iOS example apps

The `examples/ios-*` apps are standalone manual-review Xcode consumers of the
exported Apple static-core package. They are not CTest targets and are not part
of the Apple workflow gates unless a maintainer explicitly adds that coverage.
Keep their app CMake, helper script, README commands, bundle-ID override,
deployment target, asset labels, persisted report path, and simulator, device,
or Mac Catalyst launch behavior aligned as one surface.

| Example | Purpose | Start here |
| --- | --- | --- |
| `ios-benchapply` | On-device `CIccCmm::Apply` timing POC using the desktop benchmark primitives. | [examples/ios-benchapply/README.md](../examples/ios-benchapply/README.md) |
| `ios-apply-preview` | Visual profile-apply preview with source, applied, and delta panels. | [examples/ios-apply-preview/README.md](../examples/ios-apply-preview/README.md) |
| `ios-clut-editor` | Live profile-chain plus editable 3D CLUT preview for a selected or default image. | [examples/ios-clut-editor/README.md](../examples/ios-clut-editor/README.md) |

Use each example helper from the repository root:

```bash
examples/ios-apply-preview/build-ios.sh simulator --run-tests
examples/ios-benchapply/build-ios.sh simulator --run-tests
examples/ios-clut-editor/build-ios.sh simulator --run-tests
examples/ios-clut-editor/build-ios.sh maccatalyst --run-tests
TEAM_ID="$TEAM_ID" DEVICE_ID="$DEVICE_ID" \
  examples/ios-apply-preview/build-ios.sh device --launch
TEAM_ID="$TEAM_ID" DEVICE_ID="$DEVICE_ID" \
  examples/ios-benchapply/build-ios.sh device --launch
TEAM_ID="$TEAM_ID" DEVICE_ID="$DEVICE_ID" \
  examples/ios-clut-editor/build-ios.sh device --launch
```

Maintainers can run all three example sentinels with the combined sanitizers
on one disposable iOS simulator:

```bash
.github/scripts/iccdev-ios-example-smoke.sh sanitizers
```

The combined example helper is an explicit local gate. Hosted workflows do not
run it automatically or repeat the tvOS and watchOS simulator matrix.

Each helper removes bundle-ID drift by forwarding `BUNDLE_ID` to
each app-specific CMake bundle variable, uses Release by default, and launches
the simulator with `--console-pty --terminate-running-process` so repeated
terminal smokes exercise a fresh process. Device runs reject placeholder
signing values before starting the build without blocking simulator or Mac
Catalyst runs; unsigned simulator and Mac Catalyst runs ignore a globally
exported placeholder `BUNDLE_ID` and use the default bundle ID instead. The
`--run-tests` launch path is bounded by `ICCDEV_LAUNCH_TIMEOUT_SECONDS`
(default `120`) and treats the app-specific PASS sentinel as completion, so a
stuck console attachment cannot outlive a successful or failed smoke. The
`ios-clut-editor` `maccatalyst` target builds a matching Mac Catalyst
`IccProfLib2-static` archive and runs the same UIKit app on Apple Silicon Macs.

## Windows MSVC

```cmd
git clone https://github.com/InternationalColorConsortium/iccDEV.git iccdev
cd iccdev
cmake --preset vs2022-x64 -S Build/Cmake -B out/vs2022-x64
cmake --build out/vs2022-x64 --config Release -- /m /maxcpucount
```

Windows presets place iccDEV `.exe` and `.dll` runtime artifacts together under
`bin` in the build tree. Run tools from that directory or by explicit path, for
example `out\vs2022-x64\bin\Release\iccToXml.exe`; no manual PATH update is
required for iccDEV project DLLs.

For a reproducible Release build and `iccBenchApply` performance report, run:

```powershell
.\.github\scripts\iccdev-windows-release-report.ps1 `
  -BuildDir out\windows-msvc-release-report `
  -Threads '1,2,4,8,16'
```

The script records host and Visual Studio details, configure and build timing,
compiler warnings, project artifact counts and size, profile-generation time,
and the `iccBenchApply` suite's median/minimum/maximum throughput and scaling.
It writes JSON, Markdown, raw benchmark CSV, and command logs under the build
directory's `reports` folder. Use an otherwise idle machine for comparisons;
the report records results but does not assert a performance threshold.
If application-control policy blocks locally built unsigned executables or
dependencies, run the report on an approved Windows build host or CI runner;
do not disable the machine policy. `-ProfileRoot` can reuse a Testing tree
generated elsewhere, but it cannot bypass executable-signing policy.

Windows filesystems are case-insensitive by default, while the repository has
legacy paths that differ only by case. For a genuinely clean Git checkout, use
WSL2 storage rather than `/mnt/c` or `/mnt/e`, and preserve LF line endings:

```bash
git config --global core.autocrlf false
git clone https://github.com/InternationalColorConsortium/iccDEV.git
```

Keep Windows build output on a native Windows volume when measuring MSVC or
ClangCL; the WSL2 checkout recommendation is for collision-free Git and Unix
script work, not for benchmarking through a network-mounted source tree.

## Windows ClangCL

Use the Visual Studio LLVM toolset with the same vcpkg-managed dependencies as
the MSVC build:

```cmd
git clone https://github.com/InternationalColorConsortium/iccDEV.git iccdev
cd iccdev
cmake --preset vs2022-clangcl-x64 -S Build/Cmake -B out/vs2022-clangcl-x64
cmake --build out/vs2022-clangcl-x64 --config Release -- /m /maxcpucount
```

The ClangCL preset uses the same `out\vs2022-clangcl-x64\bin\Release` runtime
layout as the MSVC preset.

## Windows MSVC 2026

The `vs2026-x64` preset targets the Visual Studio 18 2026 generator and v145
toolset while preserving the VS 2022 preset's vcpkg and runtime layout. CMake
3.23 or newer is required for the preset schema. Set `VCPKG_ROOT` to the
Visual Studio 2026 vcpkg installation before configuring:

```cmd
git clone https://github.com/InternationalColorConsortium/iccDEV.git iccdev
cd iccdev
set "VCPKG_ROOT=C:\Program Files\Microsoft Visual Studio\2026\Community\VC\vcpkg"
cmake --preset vs2026-x64 -S Build/Cmake -B out/vs2026-x64
cmake --build out/vs2026-x64 --config Release -- /m /maxcpucount
```

## Windows MinGW UCRT64

Install MSYS2 UCRT64 packages for the selected feature set. A core command-line
tool build with `ENABLE_ICCJSON=OFF` uses GCC, CMake, Ninja, and libxml2:

`cmd.exe`:

```cmd
pacman -S --needed ^
  mingw-w64-ucrt-x86_64-gcc ^
  mingw-w64-ucrt-x86_64-cmake ^
  mingw-w64-ucrt-x86_64-ninja ^
  mingw-w64-ucrt-x86_64-make ^
  mingw-w64-ucrt-x86_64-libxml2

set PATH=C:\msys64\ucrt64\bin;C:\msys64\usr\bin;%PATH%
cmake --preset mingw-x64 -S Build/Cmake -B out/mingw-x64 ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DENABLE_TOOLS=ON ^
  -DENABLE_ICCXML=ON ^
  -DENABLE_ICCJSON=OFF ^
  -DENABLE_IMAGE_TOOLS=OFF ^
  -DENABLE_WXWIDGETS=OFF ^
  -DENABLE_CMM_TOOLS=OFF ^
  -DENABLE_IIS_TOOLS=OFF
cmake --build out/mingw-x64 --target iccDumpProfile --parallel
```

The MinGW preset writes runnable tools to `out\mingw-x64\bin`, for example
`out\mingw-x64\bin\iccDumpProfile.exe`.

PowerShell:

```powershell
pacman -S --needed `
  mingw-w64-ucrt-x86_64-gcc `
  mingw-w64-ucrt-x86_64-cmake `
  mingw-w64-ucrt-x86_64-ninja `
  mingw-w64-ucrt-x86_64-make `
  mingw-w64-ucrt-x86_64-libxml2

$env:PATH = 'C:\msys64\ucrt64\bin;C:\msys64\usr\bin;' + $env:PATH
cmake --preset mingw-x64 -S Build/Cmake -B out/mingw-x64 `
  -DCMAKE_BUILD_TYPE=Release `
  -DENABLE_TOOLS=ON `
  -DENABLE_ICCXML=ON `
  -DENABLE_ICCJSON=OFF `
  -DENABLE_IMAGE_TOOLS=OFF `
  -DENABLE_WXWIDGETS=OFF `
  -DENABLE_CMM_TOOLS=OFF `
  -DENABLE_IIS_TOOLS=OFF
cmake --build out/mingw-x64 --target iccDumpProfile --parallel
```

Install `mingw-w64-ucrt-x86_64-nlohmann-json` and set
`-DENABLE_ICCJSON=ON` when building `IccJSON2`, `IccConnect2`,
`iccToJson` / `iccFromJson`, or the JSON runtime-configuration tools
(`iccApplyNamedCmm`, `iccApplyProfiles`, and `iccApplySearch`).

For a dependency-light local compiler sanity check, use the static core preset.
It disables XML and image tools, but still builds the core library, JSON library,
IccConnect, JSON CLI tools, and the IccConnect threaded CMM regression target:

`cmd.exe`:

```cmd
set PATH=C:\msys64\ucrt64\bin;C:\msys64\usr\bin;%PATH%
cmake --preset mingw-core-x64 -S Build/Cmake -B out/mingw-core-x64
cmake --build out/mingw-core-x64 --parallel
ctest --test-dir out/mingw-core-x64 -R "iccconnect|icc-dump-profile-smoke" --output-on-failure --no-tests=error
```

PowerShell:

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;C:\msys64\usr\bin;' + $env:PATH
cmake --preset mingw-core-x64 -S Build/Cmake -B out/mingw-core-x64
cmake --build out/mingw-core-x64 --parallel
ctest --test-dir out/mingw-core-x64 -R "iccconnect|icc-dump-profile-smoke" --output-on-failure --no-tests=error
```

## CTest Tool Suites

Enable both tools and tests to expose the script-backed tool suites through
CTest:

```bash
cmake -S Build/Cmake -B build \
  -DENABLE_TOOLS=ON \
  -DENABLE_TESTS=ON \
  -DENABLE_WXWIDGETS=OFF
cmake --build build --parallel "$(nproc)"
ctest --test-dir build -N --no-tests=error
ctest --test-dir build --output-on-failure --no-tests=error
```

Regression-only CTest helper binaries are intentionally excluded from the
default `all` product build. Build the `build-test-binaries` target before a
direct CTest run. The `check` target builds tool and test dependencies before
running the same suite:

```bash
cmake --build build --target check
```

For Visual Studio builds, pass the configuration to CTest:

```cmd
ctest --test-dir out/vs2022-x64 -C Release -N --no-tests=error
ctest --test-dir out/vs2022-x64 -C Release --output-on-failure --no-tests=error
cmake --build out/vs2022-x64 --config Release --target check
```

See <a href="https://github.com/InternationalColorConsortium/iccDEV/blob/master/docs/ctest.md">CTest tool suites</a> for the registered tests, fixtures, logs, and
add-test process.

QA flag evidence builds are enabled by `ICCDEV_ENABLE_QA_FLAGS=ON`. Convenience
presets turn on tests, tools, zlib-backed compressed tag support
(`ICC_USE_ZLIB=ON`), and QA evidence hooks for the common local toolchains:

```bash
(cd Build/Cmake && cmake --preset linux-clang-qa-flags -B ../../out/linux-clang-qa-flags)
cmake --build out/linux-clang-qa-flags --parallel "$(nproc)"

(cd Build/Cmake && cmake --preset linux-clang-qa-sanitizers)
cmake --build out/linux-clang-qa-sanitizers --parallel "$(nproc)"
```

QA builds also enable `ICCDEV_ENABLE_STRICT_WARNINGS` by default so CMake, not
workflow command lines, owns maintainer warning policy. The strict tier adds
`-Wpedantic -Werror` plus compiler-specific diagnostics: GCC treats type-limit
and attribute diagnostics as errors, while Clang treats the matching
tautological type-limit and attribute diagnostics as errors. Pass
`-DICCDEV_ENABLE_STRICT_WARNINGS=OFF` to collect QA evidence without promoting
warnings to errors. GCC and Clang QA builds also add debug symbols and frame
pointers so Release and Debug reports can be symbolized consistently.
On ELF platforms, verify the compression dependency with `ldd TOOL_PATH |
grep -E 'libz|zlib'`; `liblzma` is a separate LibXml2 dependency and is
expected only for XML-linked tools.

For local FlameGraph capture of the hybrid `iccApplyProfiles` path, use the
profiling helper after building tools:

```bash
ICCDEV_TOOLS_DIR=$PWD/build/Tools ICCDEV_TESTING_DIR=$PWD/Testing ICCDEV_PROFILE_MODE=record ICCDEV_FLAMEGRAPH_DIR=/path/to/FlameGraph .github/scripts/iccdev-hybrid-applyprofiles-profile.sh
```

The unified container sets `ICCDEV_FLAMEGRAPH_DIR=/opt/FlameGraph` to its
pinned FlameGraph checkout, so the explicit directory is needed only for a
host installation.

The helper defaults to user-space samples, DWARF call graphs, a higher sample
frequency, and a minimum sample threshold so short or kernel-heavy captures do
not produce misleading SVGs with large `unknown` blocks.

The reusable `ci-regression-checks` workflow can also run opt-in all-tool
profiling. Dispatch it with `run_tool_flamegraphs=true`; optionally set
`flamegraph_repeat` and `flamegraph_timeout` for the capture envelope. On a
successful run, download `iccdev-developer-report-<BuildType>` and open its root
`index.html`: it embeds the FlameGraph dashboard when profiling was requested.
Each manifest row records status, sample count, unknown folded-frame count, SVG
availability, and a skip or failure reason. A runner without usable `perf`
truthfully produces `SKIP` or `PERF_FAIL` rows and no SVGs; it is not a visual
capture. The artifact also contains CTest outputs,
optional hybrid timing data, and all FlameGraph capture data. The artifact
upload uses the reviewed sanitized developer-report governance exception.

```cmd
set VCPKG_ROOT=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\vcpkg
cmake --preset vs2022-x64-qa-flags -S Build/Cmake -B out/vs2022-x64-qa-flags
cmake --preset vs2022-clangcl-x64-qa-flags -S Build/Cmake -B out/vs2022-clangcl-x64-qa-flags
cmake --preset mingw-x64-qa-flags -S Build/Cmake -B out/mingw-x64-qa-flags
```

### Opt-in telemetry builds

`ICCDEV_ENABLE_TELEMETRY` defaults to `OFF` for every configuration. With it
off, apply-tool JSONL/evidence code and library CLUT/threaded-CMM counters are
excluded at compile time. The apply tools reject telemetry options in these
builds. Set it to `ON` in a separate build tree to include both surfaces;
`ICC_PERF_STATS_FILE` then selects a library counter report at runtime. The
older `ICCDEV_ENABLE_PERF_MONITORING=ON` option remains a deprecated alias,
including when reconfiguring an existing build tree. An `ON` legacy value takes
precedence over `ICCDEV_ENABLE_TELEMETRY=OFF`; set the legacy option to `OFF`
before disabling telemetry in that build tree.

The telemetry presets keep their outputs separate from ordinary builds:

```sh
(cd Build/Cmake && cmake --preset linux-clang-telemetry && cmake --build --preset linux-clang-telemetry --parallel)
(cd Build/Cmake && cmake --preset macos-clang-telemetry && cmake --build --preset macos-clang-telemetry --parallel)
```

Linux GCC, Windows MSVC, ClangCL and MinGW, and macOS Xcode have matching
`*-telemetry` configure and build presets. Single-config presets select
Release by default; override with `-DCMAKE_BUILD_TYPE=MinSizeRel` or `Debug`.
For Visual Studio or Xcode, select the configuration at build time with
`--config Release`, `--config MinSizeRel`, or `--config Debug`. Use distinct
build directories when comparing enabled and disabled binaries.

### Linux AVX2 and AVX-512 CLUT build

Linux and WSL2 can use paired Clang presets for portable, AVX2, and AVX-512
CLUT comparisons. The presets hold the compiler, Release configuration, QA
flags, enabled tools and tests, disabled wxWidgets UI, and disabled AVX2
diagnostics constant:

```bash
cmake --preset linux-clang-clut-baseline-qa-flags \
  -S Build/Cmake -B out/clut-baseline
cmake --preset linux-clang-clut-avx2-qa-flags \
  -S Build/Cmake -B out/clut-avx2
cmake --preset linux-clang-clut-avx512-qa-flags \
  -S Build/Cmake -B out/clut-avx512

cmake --build out/clut-baseline --parallel "$(nproc)"
cmake --build out/clut-avx2 --parallel "$(nproc)"
cmake --build out/clut-avx512 --parallel "$(nproc)"
```

The AVX-512 preset inherits the AVX2 preset so AVX2 remains the intermediate
runtime fallback. The focused CLUT test uses distinct values at every grid
point so its expected output checks both corner selection and interpolation
weights. Its eight-, nine-, eleven-, and fourteen-output fixtures validate
fallback behavior, while the fifteen-output fixture covers a full AVX2 vector
plus a masked tail and the corresponding AVX-512 path.

To inspect AVX2 dispatch or set source breakpoints, add
`-DICC_AVX2_CLUT_DEBUG=ON`. This emits the CPU decision, output channel count,
corner offsets, interpolation weights, and per-kernel elapsed nanoseconds
through `IccSignatureUtils.h`. It is intentionally diagnostic-only: trace
logging and timing are compiled out when the option is `OFF`, so do not use a
debug-trace build for throughput benchmarks.

### Windows AVX2 CLUT build

`vs2022-clangcl-x64-avx2-qa-flags` enables the optional AVX2 3D CLUT
interpolation implementation. It compiles the AVX2 code in a separate
translation unit and dispatches only after CPUID and XGETBV verify OS AVX
state, so the resulting binary retains the scalar/SSE fallback on other x64
CPUs.

```cmd
set VCPKG_ROOT=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\vcpkg
cmake --preset vs2022-clangcl-x64-clut-baseline-qa-flags -S Build/Cmake -B out/vs2022-clangcl-x64-clut-baseline-qa-flags
cmake --preset vs2022-clangcl-x64-avx2-qa-flags -S Build/Cmake -B out/vs2022-clangcl-x64-avx2-qa-flags
cmake --build out/vs2022-clangcl-x64-clut-baseline-qa-flags --config Release --target IccProfLib2 -- /m /maxcpucount
cmake --build out/vs2022-clangcl-x64-avx2-qa-flags --config Release -- /m /maxcpucount
ctest --test-dir out/vs2022-clangcl-x64-avx2-qa-flags -C Release --output-on-failure --no-tests=error
```

The Visual Studio presets run vcpkg manifest installation during
configuration, so separate `vcpkg integrate install` and `vcpkg install`
commands are not required. The dedicated CLUT comparison presets suppress the
repository's existing Microsoft CRT compatibility deprecations; other Windows
presets continue to report them.

The preset is intentionally opt-in. Enable `ICCDEV_ENABLE_AVX2=ON` only for
x86-64 compiler targets that accept the required ISA flag; CMake validates the
compiler flag during configuration. Native MSVC reports an explicit skip and
keeps SSE2 because its measured AVX2 path was slower; use ClangCL on Windows.
The tracked 3D RGB-to-8CLR, RGB-to-9CLR, RGB-to-BCLR, RGB-to-ECLR, and
RGB-to-FCLR ICC v5 fixtures span eight, nine, eleven, fourteen, and fifteen
outputs. On an AVX2-capable x86-64 host, the fifteen-output fixture enters
the AVX2 helper; the lower output counts use the SSE2 fallback.

For an interleaved Release comparison across every supported output count:

```powershell
.github\scripts\iccdev-windows-clut-avx2-benchmark.ps1 `
  -BaselineBuildDir out\vs2022-clangcl-x64-clut-baseline-qa-flags `
  -Avx2BuildDir out\vs2022-clangcl-x64-avx2-qa-flags `
  -Iterations 20000000 -Repetitions 11 `
  -AffinityCpu 30 `
  -OutputPath out\clut-avx2-benchmark.tsv
```

Every result row must report `output_vector_match=True`. The helper compares
the raw float bits for each output lane; a rounded aggregate checksum is not a
sufficient correctness check. Keep both benchmark builds on ClangCL; comparing
native MSVC against ClangCL also measures a compiler change.

For a Windows debugging session, use the dedicated diagnostics preset:

```cmd
cmake --preset vs2022-clangcl-x64-avx2-diagnostics -S Build/Cmake -B out/vs2022-clangcl-x64-avx2-diagnostics
cmake --build out/vs2022-clangcl-x64-avx2-diagnostics --config Debug -- /m /maxcpucount
```

Set source breakpoints in
`IccTraceAvx2ClutDispatch()` or `IccTraceAvx2ClutKernel()` in
`IccSignatureUtils.h` to inspect the selected path and kernel inputs.

### Windows AVX-512 CLUT build

`vs2022-clangcl-x64-avx512-qa-flags` adds the experimental AVX-512
implementation while retaining AVX2 and scalar/SSE fallbacks. The AVX-512
translation unit is compiled separately, and runtime dispatch requires CPUID
AVX-512F support plus XGETBV confirmation that XMM, YMM, opmask, and ZMM state
are enabled by the operating system.

```cmd
cmake --preset vs2022-clangcl-x64-avx512-qa-flags -S Build/Cmake -B out/vs2022-clangcl-x64-avx512-qa-flags
cmake --build out/vs2022-clangcl-x64-avx512-qa-flags --config Release -- /m /maxcpucount
ctest --test-dir out/vs2022-clangcl-x64-avx512-qa-flags -C Release --output-on-failure --no-tests=error
```

`ICCDEV_ENABLE_AVX512=ON` is independently opt-in and defaults to `OFF`.
The Windows preset also enables AVX2 so AVX2-capable systems retain that
intermediate fallback when AVX-512 is unavailable.

## Runtime packaging

Top-level CMake builds can also emit runtime packages with CPack without changing
the legacy `dist-bin` archive flow:

```bash
cmake -S Build/Cmake -B build -DCMAKE_BUILD_TYPE=Release -DENABLE_TOOLS=ON -DENABLE_SHARED_LIBS=ON
cmake --build build --parallel "$(nproc)"
cmake --build build --target package-sha256
```

The `runtime` install component includes command-line tools, shared runtime
libraries, package notes, the project license, a version manifest, and a generated
tool catalog. Development headers, CMake package exports, and static archives are
installed by the `dev` component. Linux builds generate ZIP packages by default
and add DEB or RPM packages when the corresponding local CPack backend is
available. The `ci-latest-release` workflow runs the Linux CPack runtime-package
smoke and uploads the `reficcmax-runtime-packages-linux` artifact.

Its Windows release bundle includes the tested `IccDEVCmm.dll` and usage guide
under `IccDEVCmm/` as well as the DLL at the bundle root for runtime loading.
The Windows job runs `iccdev.windows-iccdevcmm-smoke` before upload. The manual
`windows_vcpkg_source` input defaults to manifest installation; the
`pinned-release-bundle` choice uses the immutable
<a href="https://github.com/InternationalColorConsortium/iccDEV/releases/tag/vcpkg-win-23241-libheif-deps">vcpkg-win-23241-libheif-deps release</a>
in classic mode after checking its fixed SHA-256 digest. This option changes
only the Windows release build's dependency source.

## Shared library exports

`ENABLE_SHARED_LIBS` defaults to `ON`, so a default Windows build links against
`IccProfLib2.dll`. MSVC exports come from CMake's
`WINDOWS_EXPORT_ALL_SYMBOLS`, while MinGW uses the linker
`--export-all-symbols` option so its import library contains unannotated C++
functions even when other symbols have explicit exports. MSVC is deliberately
excluded from the `ICCPROFLIBDLL_EXPORTS` definition in
`Build/Cmake/IccProfLib/CMakeLists.txt`.
That arrangement dates from #764, and the same file records why hidden visibility
is not used on GCC/Clang -- `ICCPROFLIB_API` annotations are incomplete
(~308 partial uses across 43 headers) and `IccXML` has none at all.

### Exported global data (#1888, fixed in #2219)

One consequence of that arrangement cost several CI rounds before it was fixed:

> `WINDOWS_EXPORT_ALL_SYMBOLS` auto-exports **functions**. Exported global
> **variables** still require explicit `dllexport`/`dllimport`. IccProfLib
> carried none, so referencing one from outside the library failed to link on
> Windows shared builds with `LNK2019`/`LNK1120`, while every function in the
> same header linked normally.

Linux and macOS have no import-library model and were never affected, so this
never appeared in a local pre-flight on those platforms.

Eight globals are involved: `g_pIccMatrixSolver` and `g_pIccMatrixInverter`
(`IccSolve.h`), and `icD50XYZ`, `icD50XYZxx` and the four `icMsgValidate*`
message prefixes (`IccUtil.h`). They now carry `ICCPROFLIB_DATA_API`, a macro
kept deliberately separate from `ICCPROFLIB_API` so real `dllexport`/`dllimport`
could be added without flipping the ~308 incomplete `ICCPROFLIB_API` annotations
and changing how every class and function is exported. The shared IccProfLib
target defines `ICCPROFLIBDLL_DATA_EXPORTS` `PRIVATE` and
`ICCPROFLIBDLL_DATA_IMPORTS` `INTERFACE`, so anything linking it -- in-tree tools
and `find_package()` consumers alike -- sees `dllimport`. The static target
deliberately gets neither and keeps a plain `extern`.

Nothing special is needed to consume these symbols now. Link
`RefIccMAX::IccProfLib2` and reference them; the workarounds the tree used to
carry are gone (#2154):

- **Tools** -- `iccDumpProfile`, `iccProfilePlot` and `wxProfileDump` linked
  `IccProfLib2-static` on Windows shared builds; all three now link
  `${TARGET_LIB_ICCPROFLIB}` on every platform.
- **Regression executables** -- the `${ICCDEV_TEST_LIB_ICCPROFLIB}` indirection
  that applied the same fallback is retired; tests link
  `${TARGET_LIB_ICCPROFLIB}` directly.
- **Consumers that also link `IccXML`/`IccJson`** could never use that fallback
  anyway, since those libraries link `IccProfLib` `PUBLIC` and a static copy
  would load the library twice in one process. That constraint is moot now.

One case still needs a line of CMake: a **hand-built imported target**, which
inherits nothing. `install(EXPORT)` carries the `INTERFACE` definition, and
`Build/Cmake/Modules/FindRefIccMAX.cmake` and `examples/hello-iccdev` set it
explicitly for the same reason -- but a consumer that constructs its own
`IMPORTED` target from a found library path must add
`INTERFACE_COMPILE_DEFINITIONS "ICCPROFLIBDLL_DATA_IMPORTS"` to it, on the
shared target only. Without it the macro compiles empty and Windows is back to
`LNK2019`.

Two CTests hold the fix in place, and they fail differently on purpose. An
in-tree target that cannot link takes the whole Windows build down rather than
turning one test red, so `iccdev.proflib-exported-data-linkage` (in-tree, all
platforms) pins the linkage and the literal values, while
`iccdev.proflib-exported-data-dll-linkage` configures and compiles a consumer
**out of tree** at test time and reports a lost annotation as a single failing
test with the `LNK2019` in its log.

A third test, `iccdev.installed-package-consumer`, covers the same annotation
one step further out -- on the *installed* package rather than the build tree.
It stages an install into a temporary prefix and then builds and runs three
consumers against it: `find_package(RefIccMAX CONFIG)`, `find_package(RefIccMAX
MODULE)` through `FindRefIccMAX.cmake`, and `examples/hello-iccdev` itself. A
fourth arm repeats MODULE mode with a target-less `RefIccMAXConfig.cmake`
planted earlier on `CMAKE_PREFIX_PATH`, the shape every install before #712 has.
Each
arm pins the library it resolved back to the staged prefix, so a machine with
iccDEV installed system-wide cannot quietly satisfy the test with that copy
instead. The MODULE arm additionally asserts the imported target still carries
`ICCPROFLIBDLL_DATA_IMPORTS`, which no compile or link step would notice off
Windows because `IccProfLibConf.h`'s non-PC branch never reads the macro. The
arms are skipped, with a logged reason, on sanitizer builds (the out-of-tree
consumers are not instrumented) and the MODULE arms on static-only builds.

`IccUtil.h` also declared `icInfo` until #1897, but that one had no definition
anywhere in the tree and so failed to link on every platform -- a dangling
declaration rather than an export problem. It is gone; construct a `CIccInfo`
where one is needed. Annotate a new exported *variable*
`ICCPROFLIB_DATA_API`, not `ICCPROFLIB_API`: only the former exports data on
Windows.

`IccSetMatrixSolver()` and `IccSetMatrixInverter()` remain the supported way to
install a custom solver: they are functions, and they do not depend on the
caller writing through an imported pointer.

See `.github/ci/regression/README.md` for the test-side rules.

## Namespace wrapping (known defect)

`ENABLE_USEICCDEVNAMESPACE` defaults to `OFF`
(`Build/Cmake/CMakeLists.txt:565`). **Turning it `ON` does not produce a
library.** Configure succeeds and prints `>>> Namespace wrapping enabled
(iccDEV)`, then `IccProfLib2` fails to compile; no tool or test is reached.
This is tracked as #2152 and is documented here because the option looks
supported at configure time.

```bash
cmake -S Build/Cmake -B build-ns -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release \
  -DENABLE_USEICCDEVNAMESPACE=ON -DENABLE_TOOLS=OFF -DENABLE_TESTS=OFF \
  -DENABLE_WXWIDGETS=OFF -DENABLE_SHARED_LIBS=ON -DENABLE_STATIC_LIBS=OFF
cmake --build build-ns -j4
# Clang 18.1.3: 70 errors, first at IccProfLib/IccCAM.cpp:81:
#   use of undeclared identifier 'CIccCamConverter';
#   did you mean 'iccDEV::CIccCamConverter'?
# GCC 13.3.0: 925 errors, same first site:
#   'CIccCamConverter' has not been declared
```

The two error counts are for the same tree and the same first failure. Take
that as a warning about counts: the number depends on how far a compiler
carries on after the first unresolved scope, so it measures diagnostic
recovery, not how much work is left.

The option is not broken so much as **half-applied**. It defines
`USEICCDEVNAMESPACE=1` (`Build/Cmake/CMakeLists.txt:709-711`), which opens
`namespace iccDEV` in `IccProfLib/IccProfLibConf.h:67` and closes it at `:200`.
Every other file must opt in with its own `#ifdef USEICCDEVNAMESPACE` block,
and many never did:

| Location | Files with no guard |
|----------|---------------------|
| `IccProfLib/*.cpp` | 16 of 39 |
| `IccProfLib/*.h` | 13 of 47 |
| `IccXML/IccLibXML/*.cpp` | 2 of 7 |
| `IccXML/IccLibXML/*.h` | 4 of 8 |
| `IccConnect/IccLibConnect` | none - fully guarded |

So a header that wraps declares `iccDEV::CIccFoo` while its unwrapped `.cpp`
defines a global `CIccFoo`, and the definition matches no declaration.
`IccCAM.h` (guards at `:74` and `:159`) against `IccCAM.cpp` (zero occurrences)
is the cleanest instance, and is where the build stops first. The build never
reaches `IccXML`, whose own gaps are listed above for completeness.

Finishing the rollout would be a per-file decision, not a sweep, and the
per-file question is open rather than settled. Not every unguarded header wants
the guard: `IccProfLibVer.h` holds a single version macro, and
`icProfileHeader.h` holds the on-disk ICC structures and signature enums in
deliberately C-style form. Whether headers of that kind stay outside the
namespace by design is part of what #2152 asks.

Two traps are worth knowing before spending time here:

> **A single-header syntax probe will not scope this.** `IccCmm.h` *has* the
> guard, yet `clang++ -fsyntax-only -DUSEICCDEVNAMESPACE=1` on a file that
> includes only it still errors, because it pulls in unguarded siblings such as
> `IccTagEmbedIcc.h`. Such a probe reflects the include graph, not the work
> remaining. Only a full library build says anything trustworthy.

> **This is not the same defect as the export-annotation gap** described in the
> section above, even though #176 is titled `Known Defect |
> ENABLE_USEICCDEVNAMESPACE=ON`. That issue's body is about the vcpkg port
> building static libraries only and shared builds failing for want of symbol
> exports, and the #764/#784/#823/#966/#1193 history sits with it on the shared
> library and visibility side. Namespace scoping is a separate incomplete
> rollout that fails under both Clang and GCC on Linux before any linking
> happens. Both are incomplete; they are unrelated defects.

Test sources are written as though the option worked: 25 of the 91 regression
sources under `.github/ci/regression/` carry `#ifdef USEICCDEVNAMESPACE`
blocks, as does all of `IccConnect`. Those paths are currently unexercised,
since no build can enable them.

Measured on `master` `054eb006`, Ubuntu 24.04 (WSL2), Unix Makefiles, Release,
with both Clang 18.1.3 and GCC 13.3.0.

## Instrumentation Builds

Use CMake options for instrumentation. Choose a separate build directory
when changing compiler or instrumentation so cached settings stay isolated.
Use `CC=clang` and `CXX=clang++` for environment compiler selection.
Run the examples below from the repository root. The preset commands change
into `Build/Cmake`, where `CMakePresets.json` lives; the direct-CMake commands
select the same source directory with `-S Build/Cmake`.

The following preset builds are independent copy/paste one-liners. Run them
from the repository root. They configure by preset and build the explicit
binary directory, which is valid even when consuming an older tree without a
same-named build preset:

```bash
# ASan only
(cd Build/Cmake && cmake --preset linux-clang-asan) && cmake --build out/linux-clang-asan --parallel "$(nproc)"

# TSan only
(cd Build/Cmake && cmake --preset linux-clang-tsan) && cmake --build out/linux-clang-tsan --parallel "$(nproc)"

# MSan with pinned instrumented libc++, libc++abi, and libxml2
.github/scripts/iccdev-build-msan-libcxx.sh --prefix "$PWD/out/msan-runtime" && export ICCDEV_MSAN_LIBCXX_DIR="$PWD/out/msan-runtime" && (cd Build/Cmake && cmake --preset linux-clang-msan) && cmake --build out/linux-clang-msan --parallel "$(nproc)"
```

Verify the expected runtime before using the resulting logs as sanitizer
evidence:

```bash
nm -D out/linux-clang-asan/Tools/IccDumpProfile/iccDumpProfile | grep __asan_init
nm -D out/linux-clang-tsan/Tools/IccApplyProfiles/iccApplyProfiles | grep __tsan_init
ldd out/linux-clang-msan/Tools/IccFromXml/iccFromXml && nm -D out/linux-clang-msan/Tools/IccFromXml/iccFromXml | grep __msan_init
```

The MSan `ldd` output must resolve libc++, libc++abi, and libxml2 from
`$ICCDEV_MSAN_LIBCXX_DIR/lib` and must not resolve libstdc++.

These direct CMake equivalents are also independent copy/paste one-liners:

```bash
# ASan only
cmake -S Build/Cmake -B out/linux-clang-asan-manual -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Debug -DENABLE_ASAN=ON -DENABLE_TESTS=ON -DENABLE_TOOLS=ON -DENABLE_WXWIDGETS=OFF -DENABLE_LTO=OFF && cmake --build out/linux-clang-asan-manual --parallel "$(nproc)"

# TSan only
cmake -S Build/Cmake -B out/linux-clang-tsan-manual -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Debug -DENABLE_TSAN=ON -DENABLE_TESTS=ON -DENABLE_TOOLS=ON -DENABLE_WXWIDGETS=OFF -DENABLE_LTO=OFF && cmake --build out/linux-clang-tsan-manual --parallel "$(nproc)"

# MSan; bootstrap out/msan-runtime first with iccdev-build-msan-libcxx.sh
export ICCDEV_MSAN_LIBCXX_DIR="$PWD/out/msan-runtime" && cmake -S Build/Cmake -B out/linux-clang-msan-manual -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Debug -DENABLE_MSAN=ON -DENABLE_TESTS=ON -DENABLE_TOOLS=ON -DENABLE_WXWIDGETS=OFF -DENABLE_IMAGE_TOOLS=OFF -DICC_USE_ZLIB=OFF -DENABLE_LTO=OFF -DCMAKE_C_FLAGS="-fsanitize=memory -fsanitize-memory-track-origins" -DCMAKE_CXX_FLAGS="-fsanitize=memory -fsanitize-memory-track-origins -nostdinc++ -isystem $ICCDEV_MSAN_LIBCXX_DIR/include/c++/v1" -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=memory -fsanitize-memory-track-origins -nostdlib++ -L$ICCDEV_MSAN_LIBCXX_DIR/lib -Wl,-rpath,$ICCDEV_MSAN_LIBCXX_DIR/lib -lc++ -lc++abi" -DCMAKE_SHARED_LINKER_FLAGS="-fsanitize=memory -fsanitize-memory-track-origins -nostdlib++ -L$ICCDEV_MSAN_LIBCXX_DIR/lib -Wl,-rpath,$ICCDEV_MSAN_LIBCXX_DIR/lib -lc++ -lc++abi" -DLIBXML2_INCLUDE_DIR="$ICCDEV_MSAN_LIBCXX_DIR/include/libxml2" -DLIBXML2_LIBRARY="$ICCDEV_MSAN_LIBCXX_DIR/lib/libxml2.so" && cmake --build out/linux-clang-msan-manual --parallel "$(nproc)"
```

For the combined security configuration, use a separate tree:

```bash
cmake -S Build/Cmake -B out/linux-clang-sanitizers -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Debug -DENABLE_TOOLS=ON -DENABLE_TESTS=ON -DENABLE_WXWIDGETS=OFF -DENABLE_LTO=OFF -DENABLE_ASAN=ON -DENABLE_UBSAN=ON -DENABLE_INTEGER_SANITIZER=ON -DENABLE_FLOAT_SANITIZER=ON && cmake --build out/linux-clang-sanitizers --parallel "$(nproc)"

# Coverage build; keep separate from sanitizer reproductions
cmake -S Build/Cmake -B out/linux-clang-coverage -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Debug -DENABLE_TOOLS=ON -DENABLE_TESTS=ON -DENABLE_COVERAGE=ON && cmake --build out/linux-clang-coverage --parallel "$(nproc)"

# Profiling build
CC=clang CXX=clang++ cmake -S Build/Cmake -B out/linux-profiling -G Ninja -DCMAKE_BUILD_TYPE=Release -DENABLE_TOOLS=ON -DENABLE_TESTS=ON -DENABLE_PROFILING=ON
cmake --build out/linux-profiling --target iccDumpProfile --parallel "$(nproc)"
ctest --test-dir out/linux-profiling -R '^iccdev\.profiling-smoke$' --output-on-failure --no-tests=error
```

Use the focused MSan QA helper so distribution libc++, libc++abi, and libxml2
do not create false reports:

```bash
.github/scripts/iccdev-build-msan-libcxx.sh --prefix "$PWD/out/msan-runtime"
.github/scripts/iccdev-msan-taint-qa.sh --source-dir "$PWD" --build-dir "$PWD/out/linux-clang-msan-taint" --runtime-dir "$PWD/out/msan-runtime" --out-dir "$PWD/out/msan-taint-evidence"
```

Do not enable coverage while reproducing sanitizer findings; coverage
instrumentation can change optimizer and sanitizer behavior enough to mask a
bug. Maintainer-level details live in
`.github/instructions/build-system.instructions.md`.

Other preset equivalents are available for the same modes. Run every preset
from `Build/Cmake`, where `CMakePresets.json` resides:

```bash
(cd Build/Cmake && cmake --preset linux-clang-sanitizers) && cmake --build out/linux-clang-sanitizers --parallel "$(nproc)"
(cd Build/Cmake && cmake --preset linux-clang-ubsan-int-float) && cmake --build out/linux-clang-ubsan-int-float --parallel "$(nproc)"
(cd Build/Cmake && cmake --preset linux-clang-valgrind) && cmake --build out/linux-clang-valgrind --parallel "$(nproc)"
(cd Build/Cmake && cmake --preset linux-clang-coverage -B ../../out/linux-clang-coverage)
(cd Build/Cmake && cmake --preset linux-clang-profiling -B ../../out/linux-clang-profiling)
(cd Build/Cmake && cmake --preset macos-clang-sanitizers) && cmake --build out/macos-clang-sanitizers --parallel "$(sysctl -n hw.ncpu)"
(cd Build/Cmake && cmake --preset macos-clang-guard-malloc) && cmake --build out/macos-clang-guard-malloc --parallel "$(sysctl -n hw.ncpu)"
```

Bootstrap `out/msan-runtime` with `iccdev-build-msan-libcxx.sh` before using
the MSan preset. The preset is disabled when `ICCDEV_MSAN_LIBCXX_DIR` is unset
rather than silently selecting distribution libraries. The Valgrind preset
intentionally enables no compiler sanitizer; never run Valgrind against an
ASan, MSan, TSan, or UBSan build.

The `macos-clang-sanitizers` preset also selects libc++ `EXTENSIVE` hardening.
This adds standard-library precondition and bounds checks to the QA build while
leaving normal and Release presets at the SDK default. To test another Apple
libc++ tier explicitly, pass
`-DICCDEV_LIBCPP_HARDENING_MODE=none|fast|extensive|debug`; non-Apple and
non-libc++ toolchains reject non-`none` values at configure time. Use only
`_LIBCPP_HARDENING_MODE`; current Xcode libc++ has removed
`_LIBCPP_ENABLE_ASSERTIONS`.

## Maintainer Dockerfiles

`Dockerfile*` files are maintainer-owned release and CI infrastructure. General
source builds should use the platform package lists above; only maintainers
should change container package pins, published image tags, or GHCR workflows.
The canonical `ci-docker` workflow is manual-dispatch only.

| File | Maintainer purpose | Publish/validation path |
|------|--------------------|-------------------------|
| `Dockerfile` | Pinned Ubuntu unified image for runtime, MCP, and maintainer checks, with Clang/LLVM 22 defaults, a Clang 21 pair for the packaged AFL++ LLVM plugin, GCC 15.2+, sanitizer, debugger, fuzzing, git, curl, and GitHub CLI tooling. Published tags are native `linux/amd64` and `linux/arm64` manifests; Docker Desktop on Apple Silicon selects `linux/arm64`. | Follow the container maintainer preflight in \ref md_docs_2regression-container "the regression container guide" before publishing; AFL wrapper changes also need the `docs/afl-fuzzing.md` container bootstrap probe. Consumer workflows select `latest`, `ci-qa-pr-docker-testing`, `ci-publish-colourbill-ctrl`, an immutable SHA, or a release tag. |

Local development builds may use Docker's build cache to shorten edit and test
cycles. Run the final pre-push container preflight with `--no-cache` so the
published dependency envelope is still verified from the canonical base.

For reproducible maintainer checks, pass the immutable SHA tag to
`ci-iccdev-tool-tests.yml`; use `latest` only for the current `master`
baseline and a release tag for a released image.

## Python Wheel Validation

The comprehensive `_build-matrix.yml` caller uses Python 3.14 for its standard
Ubuntu/macOS builds and full Windows CTest build. This extends routine build
and test coverage to the newest supported CPython, alongside the reflectance
CLUT ownership and CI-analysis work tracked in issue #2941. Both reusable
build workflows pass that explicit input to `actions/setup-python`; their
standalone input defaults and explicit caller overrides remain unchanged.
This is the interpreter used for build/test orchestration, not a change to the
CPython 3.11-3.14 wheel support range or the separate Python 3.13 cibuildwheel
driver described below.

The `python/` package supports local editable installs, source distributions,
platform wheels, and cibuildwheel matrix validation:

```bash
python -m pip install -e "./python[dev]"
python -m pytest --rootdir . --import-mode=importlib python/tests -v --tb=short -m "not parity"
ICCDEV_BUILD_DIR=/path/to/Build python -m pytest --rootdir . --import-mode=importlib python/tests -v --tb=short -m parity
cd python
python -m build
python -m twine check dist/*.whl dist/*.tar.gz
python -m cibuildwheel --print-build-identifiers --platform linux
python -m cibuildwheel --print-build-identifiers --platform macos
python -m cibuildwheel --print-build-identifiers --platform windows
```

On Windows, run from a Developer Command Prompt or another shell where `cl.exe`
is already available. The package build reuses that environment instead of
launching another `vcvarsall.bat`, which avoids failures from very long
developer `PATH` values. Native-backed parity tests use the built iccDEV tools
for ProfileLib, XML, and JSON parity. `ci-json-python` and `ci-latest-release`
share `_build-python-wheels.yml`, using Python 3.13 to drive cibuildwheel 3.4.0
for five platform lanes and 28 CPython 3.11-3.14 wheels. Both callers run the
installed-wheel `not parity` unit suite without native build artifacts.
Every wheel target
requires binary NumPy wheels for those tests. Primary CI retains native parity and isolated
sdist tests, fails on empty test collection, and disables wheel artifact
upload for the shared matrix. Release CI enables explicitly named artifacts and validates every
expected wheel before release upload. CMake/CTest and CPack still own
the native tool and runtime packages; the Python wheels bundle the portable
core and do not depend on those package generators.
For interim GitHub wheels, Python packaging PR gates, merge criteria, and production PyPI release
steps, see [Python packaging PR, merge, and production release](python-packaging-release.md).

## vcpkg Consumers

The `ports/iccdev/` overlay port builds core static libraries and CLI tools.
The pinned vcpkg registry baseline is
`04a9d8e5212d01ee1dd9478eadd9caade4f8b0d4`. Keep the root and
`Build/Cmake` manifests, the `hello-iccdev` registry configuration, and both
vcpkg CI bootstrap paths synchronized when updating it. The overlay port
manifest intentionally has no registry baseline.
For a complete consuming-project example, see the
[`examples/hello-iccdev` README](https://github.com/InternationalColorConsortium/iccDEV/blob/master/examples/hello-iccdev/README.md).

```cmake
find_package(RefIccMAX CONFIG REQUIRED)
target_link_libraries(my_target PRIVATE RefIccMAX::IccProfLib2-static)
```

Use `CONFIG` mode for a static-only install, as above.
`Build/Cmake/Modules/FindRefIccMAX.cmake` reports not-found for one on purpose:
a static archive carries none of its own dependencies, and which ones the
consumer has to repeat depends on the options the install was built with
(`ICC_USE_ZLIB`, `ENABLE_ICCXML`) -- something a hand-written find module cannot
see. The `CONFIG` package is generated from the build that produced it and
carries them exactly.
