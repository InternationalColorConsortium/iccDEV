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
| Ubuntu | `pkg-config libheif-dev libpng-dev libjpeg-dev libtiff-dev libxml2-dev zlib1g-dev libwxgtk3.2-dev libwxgtk-media3.2-dev libwxgtk-webview3.2-dev wx-common wx3.2-headers nlohmann-json3-dev cmake make ninja-build` |
| macOS | `pkgconf libheif libpng jpeg-turbo libtiff libxml2 zlib wxwidgets nlohmann-json` |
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

MSVC and ClangCL presets use vcpkg through `VCPKG_ROOT`. For the Visual Studio
Community system vcpkg layout, set `VCPKG_ROOT` to
`C:\Program Files\Microsoft Visual Studio\2022\Community\VC\vcpkg`, or pass
`-DCMAKE_TOOLCHAIN_FILE=C:/Program Files/Microsoft Visual Studio/2022/Community/VC/vcpkg/scripts/buildsystems/vcpkg.cmake`
on the configure command line.

These presets install manifest dependencies during configuration.
A fresh build directory can reuse third-party packages from the vcpkg cache.
The default build runs `iccdev-stage-windows-runtime` to copy dependency DLLs
beside the executables. Individual CLI targets skip that step. For a targeted
x64 Release build, add the build's `vcpkg_installed\x64-windows\bin` to the
session PATH. Debug uses `vcpkg_installed\x64-windows\debug\bin`.

## Choosing a build configuration

Fresh single-configuration builds (Ninja or Make) default to Release.
Use `-DCMAKE_BUILD_TYPE=Debug` in a separate build directory for debugging.
Choose `MinSizeRel` for size optimization or `RelWithDebInfo` for an
optimized build with debug symbols.
An existing cache keeps its build type. On a fresh configure, an explicit
command-line or preset value takes precedence over the environment.

The following Ninja presets build the tools and enable CTest. Run from
`Build/Cmake`. For MSVC and ClangCL use an x64 Developer PowerShell with
`VCPKG_ROOT` set and the selected compiler on `PATH`.

| Toolchain | Configure, build and test preset |
|---|---|
| Windows MSVC | `windows-msvc-release` |
| Windows ClangCL | `windows-clangcl-release` |
| Windows MinGW UCRT64 | `mingw-x64-ctest` |
| Linux GCC | `linux-gcc-release` |
| Linux Clang | `linux-clang-release` |

For example, either build command below uses the same Release directory.

```powershell
cmake --preset windows-msvc-release
cmake --build --preset windows-msvc-release --parallel
cmake --build ../../out/windows-msvc-release --parallel
ctest --preset windows-msvc-release
```

To override a Ninja preset, use a separate directory for all three commands.

```powershell
cmake --preset windows-msvc-release -B ../../out/msvc-size -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build ../../out/msvc-size --parallel
ctest --test-dir ../../out/msvc-size --output-on-failure
```

Visual Studio solution builds select the configuration at build time.
Use the matching `vs2022-x64-ctest` or `vs2022-clangcl-x64-ctest` build and
test presets for Release. With a directory argument, a plain Visual Studio
build selects Debug even if `CMAKE_BUILD_TYPE` is set. Specify `--config Release`
for builds and installs, and `-C Release` for CTest and CPack. Substitute
`Debug`, `MinSizeRel` or `RelWithDebInfo` throughout for other configurations.
Ninja Multi-Config defaults to Release when available and accepts
`-DCMAKE_DEFAULT_BUILD_TYPE=Debug` at configure time.

See [iccDEV issue #3323](https://github.com/InternationalColorConsortium/iccDEV/issues/3323)
for the Windows build defaults, multi-config package names and static library
optimization settings.

## Performance feature defaults

Fresh ordinary CMake configurations, including Release, leave these options
off. The corresponding optional kernels, packed worker callbacks and TIFF
buffers, GPU loaders, and telemetry instrumentation are excluded at compile time.

| Option | Default | Build opt-in |
|--------|---------|--------------|
| `ICCDEV_LOCAL_PACKED_CPU` | `OFF` | Packed TIFF workers and related CPU shortcuts |
| `ICCDEV_LOCAL_PACKED_GPU` | `OFF` | OpenCL or CUDA backends |
| `ICCDEV_ENABLE_AVX2` | `OFF` | Runtime-dispatched AVX2 interpolation |
| `ICCDEV_ENABLE_AVX512` | `OFF` | Experimental AVX-512 interpolation |
| `ICCDEV_ENABLE_APPLE_NEON` | `OFF` | Apple arm64 eight-output interpolation |
| `ICCDEV_ENABLE_TELEMETRY` | `OFF` | Receipts and performance counters |

Selecting a GPU, SIMD, or telemetry preset explicitly enables its named features.
Select packed tool execution with `--cpu-packed`, `--gpu-packed`, or
`--gpu-grid` at runtime. AVX dispatch checks CPU and OS support. NEON builds
are restricted to supported Apple arm64 targets. Existing baseline CMM
interpolation and threading remain available in ordinary builds.

CMake preserves option values in its cache. Use a fresh build directory when
checking defaults or comparing ordinary and accelerated builds. GPU kernels
are fixed program code; eligible ICC profile values are validated and passed
as data. Compare output samples and profile bytes before interpreting timing
differences.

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
Windows OpenCL grid generation requires FP32 subnormal support and
round-to-nearest. A device that flushes subnormals to zero can change the
serialized DeviceLink samples. An explicit device selection fails if the
device lacks either capability. Automatic selection skips that device.

For the full Linux CLI suite, choose a matching configure and build preset
from the table below. Each uses its own `out/<preset>` directory. The shorter
`linux-clang-gpu` build preset remains limited to the four tools above.

| Build | Standard | With telemetry |
|-------|----------|----------------|
| Debug | `linux-clang-gpu-debug` | `linux-clang-gpu-debug-telemetry` |
| Debug with ASan and UBSan | `linux-clang-gpu-debug-asan-ubsan` | `linux-clang-gpu-debug-asan-ubsan-telemetry` |
| Release | `linux-clang-gpu-release` | `linux-clang-gpu-release-telemetry` |

For example, run this from the repository root.

```sh
(cd Build/Cmake && cmake --preset linux-clang-gpu-release && cmake --build --preset linux-clang-gpu-release --parallel)
```

Use standard Release to measure fused CPU throughput. The telemetry builds
accept `--telemetry=human` on the apply tools and use the standard CPU
transform even when runtime telemetry is off. For those builds, omit
`--require-fused` from the smoke command below and use the selected preset's
tool paths.

To select a different NVPTX compiler, configure with
`-DICCDEV_PTX_CLANG=/path/to/clang`. The default is `clang-22` or
`clang++-22`. Set `-DICCDEV_PTX_ARCH=sm_80` to change the minimum CUDA
compute capability for both TIFF and grid kernels. Choices are `sm_75`,
`sm_80`, `sm_86` (default), `sm_89`, `sm_90`, `sm_100` and `sm_120`.
The compiler and driver must support the selected target. Use
`ICCDEV_GPU_DEVICE` to select a zero-based GPU index at runtime.

GCC can emit fused multiply-add instructions for AVX-512 interpolation.
The resulting intermediate rounding can change output bytes or grid floats.
The tools check native rounding before using a GPU. If the check fails,
use the ordinary CPU path or rebuild with compatible arithmetic.

The local smoke command compares packed TIFF samples and DeviceLink grids
with the single-threaded CMM and replays an exported TIFF strip layout.
`--require-fused` checks that both images used the fused CPU path.
`--require-gpu` makes an unavailable GPU a failure. Omit that flag to
allow a device skip on a CPU-only host. Run from the repository root
after building the `linux-clang-gpu` preset.

```sh
python3 .github/scripts/iccdev-packed-cli-smoke.py --require-fused --require-gpu \
  --apply out/linux-clang-gpu/Tools/IccApplyProfiles/iccApplyProfiles \
  --link out/linux-clang-gpu/Tools/IccApplyToLink/iccApplyToLink \
  --from-xml out/linux-clang-gpu/Tools/IccFromXml/iccFromXml
```

To run the CUDA path under AddressSanitizer, set `protect_shadow_gap=0`.
With the default shadow gap, `cuInit` reports out of memory. LeakSanitizer
also reports allocations retained by the NVIDIA driver in `libcuda.so.1`.
Suppress only that library so leaks in iccDEV still fail the run, then use
the sanitizer build's tool paths in the smoke command above.

```sh
printf 'leak:libcuda.so.1\n' > cuda-lsan.supp
export ASAN_OPTIONS=protect_shadow_gap=0
export LSAN_OPTIONS=suppressions="$PWD/cuda-lsan.supp"
```

## Build presets and target architectures

Run `cmake --list-presets=all` in `Build/Cmake`. Each public configure preset
has a build preset with the same name. Both use `out/<preset-name>` under
the repository root. If you override the output directory with `-B`, pass
that directory to `cmake --build` and `ctest --test-dir`.

```bash
cd Build/Cmake
cmake --preset linux-clang-ctest
cmake --build --preset linux-clang-ctest --parallel
ctest --preset linux-clang-ctest
```

Test presets also exist for Linux GCC, Clang coverage, VS2022 MSVC and
ClangCL, MinGW, macOS Clang and Xcode. Visual Studio and Xcode test presets
select Release. The VS2026 generator requires CMake 4.2 or newer.

| Configure and build preset | Target |
|---|---|
| `linux-gcc-release`, `linux-clang-release` | Native Linux CLI tools. On x86-64, typical compiler triples are `x86_64-linux-gnu` and `x86_64-pc-linux-gnu`. |
| `vs2022-clangcl-x64`, `vs2026-clangcl-x64` | `x86_64-pc-windows-msvc` with the Visual Studio ClangCL toolset |
| `mingw-x64` | `x86_64-w64-mingw32` with MSYS2 UCRT64 |
| `linux-aarch64-gnu-core` | `aarch64-linux-gnu` static core with the GNU cross compiler |
| `windows-clangcl-arm64-core` | `aarch64-pc-windows-msvc` static core with ClangCL and Ninja |
| `wasm32-emscripten-release` | `wasm32-unknown-emscripten` CLI modules on a Linux host |

The two ARM64 core presets build `IccProfLib2-static` without external
dependencies. For Linux, put `aarch64-linux-gnu-gcc` and
`aarch64-linux-gnu-g++` on PATH. Supply `-DCMAKE_SYSROOT=/path/to/sysroot`
if the toolchain needs a separate target root. The Raspberry Pi presets
use the host GCC. Apple mobile presets select the target through the Apple
SDK and architecture. For Windows ARM64, use a Visual Studio developer shell
with the Windows SDK headers and `clang-cl`, `llvm-lib` and `ninja` on PATH.
Linking an application also requires the ARM64 runtime libraries.

For WebAssembly, activate the Emscripten SDK and set `ICCDEV_WASM_DEPS`
to the absolute path of the populated `third_party` directory from
<a href="https://github.com/InternationalColorConsortium/iccDEV/blob/master/.github/workflows/ci-pr-wasm.yml">ci-pr-wasm</a>.
The preset appears when both `EMSDK` and `ICCDEV_WASM_DEPS` are set.

## Pinned nlohmann/json revision

Set `ICCDEV_NLOHMANN_JSON_SHA` to a full commit SHA to fetch that revision
from upstream during CMake configuration. An empty value retains installed
package discovery. The first fetch requires network access. CMake caches the
source in the build directory's `_deps` tree and supports the standard
FetchContent source and disconnected controls.

The optional JSON QA presets pin `f19ae72b` and use separate build directories.
Configure, build and test presets share the same name on each platform.

| Platform | JSON QA preset | Based on |
|----------|----------------|----------|
| Windows | `vs2022-x64-json-qa` | `vs2022-x64-ctest` |
| Linux | `linux-clang-json-qa` | `linux-clang-coverage` |
| macOS | `macos-clang-json-qa` | `macos-clang-ctest` |

Run preset commands from `Build/Cmake`. For example, on Linux use

```bash
cd Build/Cmake
cmake --preset linux-clang-json-qa
cmake --build --preset linux-clang-json-qa
ctest --preset linux-clang-json-qa
```

Override `ICCDEV_NLOHMANN_JSON_SHA` with `-D` when configuring another commit.
The existing presets retain their installed-package defaults.

For manual configuration from the repository root, use a fresh build directory
when changing revisions and rebuild consumers of the public JSON interfaces.
For example, pin commit `f19ae72b` on Linux with

```bash
cmake --preset linux-clang-coverage -S Build/Cmake -B out/linux-clang-coverage-json-f19ae72b -DICCDEV_NLOHMANN_JSON_SHA=f19ae72ba9be6d51f0c360915228bfd52077f114
```

On Windows, use PowerShell with the Visual Studio vcpkg setup above.

```powershell
cmake --preset vs2022-x64 -S Build/Cmake -B out/vs2022-json-f19ae72b -DICCDEV_NLOHMANN_JSON_SHA=f19ae72ba9be6d51f0c360915228bfd52077f114
```

The Windows preset still resolves its vcpkg manifest dependencies. The fetched
JSON target supplies the headers selected by this option.

## Ubuntu

```bash
sudo apt install -y pkg-config libheif-dev libpng-dev libjpeg-dev libtiff-dev libxml2-dev zlib1g-dev \
  libwxgtk3.2-dev libwxgtk-media3.2-dev libwxgtk-webview3.2-dev \
  wx-common wx3.2-headers nlohmann-json3-dev curl git make cmake \
  clang clang-tools build-essential ninja-build

git clone https://github.com/InternationalColorConsortium/iccDEV.git iccdev
cd iccdev
cmake --preset linux-clang -S Build/Cmake -B out/linux-clang
cmake --build out/linux-clang -j"$(nproc)"
```

`ENABLE_TESTS=ON` includes the Testing CMake definitions at the project root.
`ICCDEV_ENABLE_CTEST=ON` registers the direct CLI CTests and requires
`ENABLE_TESTS=ON` and `ENABLE_TOOLS=ON`. Keep XML, JSON, image tools and
zlib enabled for the full suite. The include does not add a Testing
subproject to Xcode or Visual Studio solutions. With the default
`ICCDEV_ENABLE_CTEST=OFF`, no CTest target is added.

## Maintainer static analysis

The reusable `ci-pr-lint` workflow uses cppcheck for broad diagnostics and
clang-tidy for stable core, memory-safety, and lifetime diagnostics across
`IccProfLib`, `IccXML`, `IccJSON`, `IccConnect`, and `Tools`. It creates
separate component reports plus a combined report.
The selected file count includes headers. Cppcheck reads the compile database
for each component, and scan-build follows the targets built by Make. Static
and shared libraries can compile the same source twice. Check the
`Run cppcheck` step for each component's progress. The Ubuntu x86-64 jobs
enable HEIF, wxWidgets, AVX2 and AVX-512. They also compile the standalone
SVG writer without linking it into `iccProfileVisualize`.

Install the additional local tooling on Ubuntu:

```bash
sudo apt install -y clang-tools-22 clang-tidy-22 cppcheck libheif-dev libwxgtk3.2-dev wx-common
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
  -DENABLE_WXWIDGETS=ON \
  -DICCDEV_ENABLE_AVX2=ON \
  -DICCDEV_ENABLE_AVX512=ON \
  -DICCDEV_LINT_EXTRA_SOURCES=ON \
  -DICC_USE_ZLIB=ON \
  -DICCDEV_ENABLE_QA_FLAGS=ON \
  -DICCDEV_ENABLE_STRICT_WARNINGS=ON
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

`ci-pr-lint` compares cppcheck errors and selected Clang analyzer diagnostics
with `.github/ci/lint-reviewed-findings.json`. The audit counts each tool,
checker and source location once, even if columns or messages differ.
For a moved statement, the source-line SHA-256 and `context_sha256` must
identify one location in the file. The context is the statement and up to
five lines on either side, joined with LF and no extra trailing newline.
Entries without context match only at the original line. Changed or ambiguous
matches stay unreviewed. Keep the reviewed line number when only the location
changes.

The job summary shows baseline and current counts by checker, signed changes,
moved lines, unreviewed findings and stale entries. A new finding and a stale
entry can cancel in the count and still appear separately. Findings are
advisory. Both jobs attempt a summary even on failure. Manual runs also
attempt to upload `ci-pr-lint-reports` and `ci-pr-lint-scan-build-reports`.
Reporting and upload errors are nonblocking. PR callers use the base
revision's helper and baseline and publish a sanitized summary only.

The `scan-build` job compares HTML counts by diagnostic type with full run
[51341913712](https://github.com/InternationalColorConsortium/iccDEV/actions/runs/51341913712).
It lists unreviewed findings separately, even when counts stay flat. A match
requires the reviewed path, function, diagnostic type and context hash.
Build errors and analyzer failures still fail the job. Check the archived
summary, configuration and build logs, and HTML reports for details.

Run the cppcheck and clang-tidy audit locally. Omit `--report-only` to exit
with status 1 for unreviewed findings or stale entries.

```bash
python3 .github/scripts/audit-lint-findings.py --report-only \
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
brew install pkgconf libheif nlohmann-json libxml2 zlib wxwidgets libtiff libpng jpeg-turbo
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

Xcode places CLI executables in `Tools/<tool>/<configuration>/`. Run the
selected executable directly on a tracked input.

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
They still intentionally exclude command-line tools, image
libraries, and wxWidgets. Integrate the resulting archives into an app or
package matching device and simulator archives as an XCFramework.

These presets require Xcode on macOS. Extended presets additionally need
nlohmann-json CMake package metadata on the host; the Apple SDK supplies zlib
and LibXml2 for the mobile target. The device and simulator presets below use
arm64; change `CMAKE_OSX_ARCHITECTURES` for an Xcode-supported simulator
architecture when needed. watchOS devices use the platform's `arm64_32`
architecture.

For eight-output trilinear CPU interpolation, `-DICCDEV_ENABLE_APPLE_NEON=ON`
requires AppleClang and a single `arm64` architecture on macOS, iOS or the
iOS simulator. The option defaults to OFF. The
[iOS benchmark](../examples/ios-benchapply/README.md) accepts `APPLE_NEON=ON`
and keeps separate build trees for comparison.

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
Apple test hosts are the appropriate test mechanism for these targets. The mobile app
reports this as a non-failing gap while exercising the library-backed
capabilities those tools depend on.

The `Apple mobile core libraries` workflow discovers installed Apple SDKs,
builds every matching minimal and extended mobile-core preset, and validates
the resulting archive. NEON dispatch and one- and four-thread CLUT checksum
comparisons are manual benchmark checks; use the
[iOS benchmark helper](../examples/ios-benchapply/README.md) with
`APPLE_NEON=OFF` and `APPLE_NEON=ON` in separate builds.
Manually dispatched workflow runs upload the static libraries, generated
version headers, and build manifest as `iccdev-apple-mobile-core`.
The workflow also remains callable by trusted
workflow orchestration without uploading PR-controlled artifacts. Hosted
workflows do not run the long simulator matrix; use the
explicit local simulator commands below when that evidence is needed. Dispatch
`.github/workflows/ci-apple-mobile-core.yml` for a standalone archive build.

The manual `ci-latest-release` workflow uses one Apple Silicon `macos-15`
runner for the arm64 Python wheels, the desktop Clang and MATLAB MEX bundle,
and the Apple mobile cores, in that order. It uses the same
`.github/scripts/build-apple-mobile-core.sh` as the standalone workflow.
The script records unavailable SDKs in the manifest and requires at least
one built preset. It validates the manifest, archives and version headers
before upload. The release job repeats validation after download before
publishing `iccdev-apple-mobile-core.zip`. Neither workflow runs the
simulator or Xcode app smoke tests.

### Run the core smoke app on an iPhone, iPad, or Apple Watch

`Build/AppleMobile` is a standalone Xcode consumer of the core's exported
CMake package. UIKit (iOS/iPadOS) and SwiftUI (watchOS) hosts share
Foundation-based tests; neither enables desktop tools on the device.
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

### Manual iOS example apps

The `examples/ios-*` apps are standalone manual-review Xcode consumers of the
exported Apple static-core package. They are not part
of the Apple workflow gates unless a maintainer explicitly adds that coverage.
Keep their app CMake, helper script, README commands, bundle-ID override,
deployment target, asset labels, persisted report path, and simulator, device,
or Mac Catalyst launch behavior aligned as one surface.

| Example | Purpose | Start here |
| --- | --- | --- |
| `ios-benchapply` | Matrix and eight-output CLUT timing with single- and four-thread checksum checks. | [examples/ios-benchapply/README.md](../examples/ios-benchapply/README.md) |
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
cmake --build out/vs2022-x64 --config Release --parallel
```

Windows presets place iccDEV `.exe` and `.dll` runtime artifacts together under
`bin` in the build tree. Run tools from that directory or by explicit path, for
example `out\vs2022-x64\bin\Release\iccToXml.exe`; no manual PATH update is
required for iccDEV project DLLs.

For MinGW image tools, install `mingw-w64-ucrt-x86_64-libheif` alongside
the other UCRT64 image dependencies and use the `mingw-x64` preset.
The following `mingw-core-x64` examples build IccConnect and JSON CLI
tools with image tools disabled.

`cmd.exe`:

```cmd
set PATH=C:\msys64\ucrt64\bin;C:\msys64\usr\bin;%PATH%
cmake --preset mingw-core-x64 -S Build/Cmake -B out/mingw-core-x64
cmake --build out/mingw-core-x64 --parallel
```

PowerShell:

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;C:\msys64\usr\bin;' + $env:PATH
cmake --preset mingw-core-x64 -S Build/Cmake -B out/mingw-core-x64
cmake --build out/mingw-core-x64 --parallel
```

## Direct tool replay

Run a built tool against a tracked input and keep its complete output and exit status:

```bash
Build/Tools/IccDumpProfile/iccDumpProfile -v 1 Testing/sRGB_v4_ICC_preference.icc
```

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

A telemetry build is an instrumented build, and the fused `--cpu-packed` worker
is not compiled in. Each thread counts into its own block; the report sums the
blocks, so counts stay exact at any thread count. With the default
`ICC_PERF_CLUT_TIMING_STRIDE` of 1, every CLUT call also reads the clock twice.
On an Apple M1 (1 Mpx, 8-output CLUT, NEON on, 1, 4, and 8 threads), a
telemetry build ran at 0.74x to 0.75x of the ordinary build with
`ICC_PERF_STATS_FILE` unset, 0.31x with it set, and 0.56x to 0.60x with it set
and `ICC_PERF_CLUT_TIMING_STRIDE=64`. Linux x86-64 Clang at 1, 8, and 16
threads measured 0.29x to 0.35x and 0.72x to 0.88x for the same two settings.
Output checksums were identical in all cases. Take throughput from an ordinary
Release build and counters from a separate telemetry build.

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

These Release presets use the same Clang QA flags with wxWidgets and
AVX2 diagnostics disabled.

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

Use linear mode (`0`) when comparing the SIMD paths. On supported hosts
AVX-512 handles 8 through 16 outputs and takes precedence over AVX2.
The AVX2 fallback handles 15 outputs. To inspect dispatch, configure a
separate AVX2 build with `-DICC_AVX2_CLUT_DEBUG=ON`.

### Windows AVX2 CLUT build

Follow the [AVX2 CLUT guide](avx2-clut-diagnostics.md) for matched ClangCL
builds, runtime checks and benchmarks. Use linear interpolation (mode `0`)
to exercise `CIccCLUT::Interp3d()`. The AVX2 preset selects the kernel for
15 outputs when CPUID and XGETBV confirm support. Native MSVC retains SSE2
after measured AVX2 regressions.

`ICCDEV_ENABLE_AVX2` defaults to `OFF`. CMake checks compiler support on
x86-64 and confines the ISA flag to `IccTagLutAvx2.cpp`.

### Windows AVX-512 CLUT build

`vs2022-clangcl-x64-avx512-qa-flags` compiles the experimental AVX-512
implementation while retaining AVX2 and scalar/SSE fallbacks. Runtime AVX-512
dispatch is intentionally disabled on Windows: matched measurements did not
show a repeatable throughput win, including a regression in the 8-output,
4-thread workload. This preset validates AVX-512 compile/link integration; it
does not enable the AVX-512 runtime path.

```cmd
cmake --preset vs2022-clangcl-x64-avx512-qa-flags -S Build/Cmake -B out/vs2022-clangcl-x64-avx512-qa-flags
cmake --build out/vs2022-clangcl-x64-avx512-qa-flags --config Release -- /m /maxcpucount
```

`ICCDEV_ENABLE_AVX512=ON` is independently opt-in and defaults to `OFF`.
The Windows preset also enables AVX2, which remains available alongside the
existing scalar/SSE fallback.

## Runtime packaging

Top-level CMake builds emit runtime packages with CPack:

```bash
cmake -S Build/Cmake -B build -DCMAKE_BUILD_TYPE=Release -DENABLE_TOOLS=ON -DENABLE_SHARED_LIBS=ON
cmake --build build --parallel "$(nproc)"
cmake --build build --target package-sha256
```

For a binary tarball of the current build, use
`cmake --build build --target dist-bin`. This target builds the configured
runtime executables and shared iccDEV libraries, then packages files selected
by the `runtime` install component. It creates a `.tar.gz` beside the other
packages. Configure with `-DENABLE_SHARED_LIBS=OFF -DENABLE_STATIC_LIBS=ON`
to link the RefIccMAX libraries statically into the tools.
MinGW archives require the matching MSYS2 UCRT64 runtime DLLs on `PATH`.
Run `package-sha256` last if another packaging target rewrites an archive.

The `runtime` install component includes command-line tools, shared runtime
libraries, package notes, the project license, a version manifest, and a generated
tool catalog. Development headers, CMake package exports, and static archives are
installed by the `dev` component. Linux builds generate ZIP packages by default
and add DEB or RPM packages when the corresponding local CPack backend is
available. The `ci-latest-release` workflow runs the Linux CPack runtime-package
smoke and uploads the `reficcmax-runtime-packages-linux` artifact.

Its Windows release bundle includes the tested `IccDEVCmm.dll` and usage guide
under `IccDEVCmm/` as well as the DLL at the bundle root for runtime loading.
The manual
`windows_vcpkg_source` input defaults to manifest installation. That path clones
vcpkg into the runner's temporary directory, checks out the manifest's
`builtin-baseline`, and bootstraps the matching tool before installing.
The `pinned-release-bundle` choice uses the immutable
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

To check the export contract manually, install to an isolated prefix and
configure `examples/hello-iccdev` against that exact prefix. Build and run the
consumer executable, and inspect the compiler and linker output directly.

`IccUtil.h` also declared `icInfo` until #1897, but that one had no definition
anywhere in the tree and so failed to link on every platform -- a dangling
declaration rather than an export problem. It is gone; construct a `CIccInfo`
where one is needed. Annotate a new exported *variable*
`ICCPROFLIB_DATA_API`, not `ICCPROFLIB_API`: only the former exports data on
Windows.

`IccSetMatrixSolver()` and `IccSetMatrixInverter()` remain the supported way to
install a custom solver: they are functions, and they do not depend on the
caller writing through an imported pointer.

See `docs/testing.md` for direct command line validation.

## Namespace wrapping (known defect)

`ENABLE_USEICCDEVNAMESPACE` defaults to `OFF`
(`Build/Cmake/CMakeLists.txt:565`). **Turning it `ON` does not produce a
library.** Configure succeeds and prints `>>> Namespace wrapping enabled
(iccDEV)`, then `IccProfLib2` fails to compile; no tool or test is reached.
This is tracked as #2152 and is documented here because the option looks
supported at configure time.

```bash
cmake -S Build/Cmake -B build-ns -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release \
  -DENABLE_USEICCDEVNAMESPACE=ON -DENABLE_TOOLS=OFF \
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
cmake -S Build/Cmake -B out/linux-clang-asan-manual -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Debug -DENABLE_ASAN=ON -DENABLE_TOOLS=ON -DENABLE_WXWIDGETS=OFF -DENABLE_LTO=OFF && cmake --build out/linux-clang-asan-manual --parallel "$(nproc)"

# TSan only
cmake -S Build/Cmake -B out/linux-clang-tsan-manual -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Debug -DENABLE_TSAN=ON -DENABLE_TOOLS=ON -DENABLE_WXWIDGETS=OFF -DENABLE_LTO=OFF && cmake --build out/linux-clang-tsan-manual --parallel "$(nproc)"

# MSan; bootstrap out/msan-runtime first with iccdev-build-msan-libcxx.sh
export ICCDEV_MSAN_LIBCXX_DIR="$PWD/out/msan-runtime" && cmake -S Build/Cmake -B out/linux-clang-msan-manual -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Debug -DENABLE_MSAN=ON -DENABLE_TOOLS=ON -DENABLE_WXWIDGETS=OFF -DENABLE_IMAGE_TOOLS=OFF -DICC_USE_ZLIB=OFF -DENABLE_LTO=OFF -DCMAKE_C_FLAGS="-fsanitize=memory -fsanitize-memory-track-origins" -DCMAKE_CXX_FLAGS="-fsanitize=memory -fsanitize-memory-track-origins -nostdinc++ -isystem $ICCDEV_MSAN_LIBCXX_DIR/include/c++/v1" -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=memory -fsanitize-memory-track-origins -nostdlib++ -L$ICCDEV_MSAN_LIBCXX_DIR/lib -Wl,-rpath,$ICCDEV_MSAN_LIBCXX_DIR/lib -lc++ -lc++abi" -DCMAKE_SHARED_LINKER_FLAGS="-fsanitize=memory -fsanitize-memory-track-origins -nostdlib++ -L$ICCDEV_MSAN_LIBCXX_DIR/lib -Wl,-rpath,$ICCDEV_MSAN_LIBCXX_DIR/lib -lc++ -lc++abi" -DLIBXML2_INCLUDE_DIR="$ICCDEV_MSAN_LIBCXX_DIR/include/libxml2" -DLIBXML2_LIBRARY="$ICCDEV_MSAN_LIBCXX_DIR/lib/libxml2.so" && cmake --build out/linux-clang-msan-manual --parallel "$(nproc)"
```

For the combined security configuration, use a separate tree:

```bash
cmake -S Build/Cmake -B out/linux-clang-sanitizers -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Debug -DENABLE_TOOLS=ON -DENABLE_WXWIDGETS=OFF -DENABLE_LTO=OFF -DENABLE_ASAN=ON -DENABLE_UBSAN=ON -DENABLE_INTEGER_SANITIZER=ON -DENABLE_FLOAT_SANITIZER=ON && cmake --build out/linux-clang-sanitizers --parallel "$(nproc)"

# Coverage build; keep separate from sanitizer reproductions
cmake -S Build/Cmake -B out/linux-clang-coverage -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Debug -DENABLE_TOOLS=ON -DENABLE_COVERAGE=ON && cmake --build out/linux-clang-coverage --parallel "$(nproc)"

# Profiling build
CC=clang CXX=clang++ cmake -S Build/Cmake -B out/linux-profiling -G Ninja -DCMAKE_BUILD_TYPE=Release -DENABLE_TOOLS=ON -DENABLE_PROFILING=ON
cmake --build out/linux-profiling --target iccDumpProfile --parallel "$(nproc)"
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

In the unified maintainer container, invoke Valgrind and the built ICC tools
directly. Their diagnostics remain visible in the terminal. Analyzer findings
make the command fail through `--error-exitcode=86`.

```bash
cmake -S /workspace/iccDEV/Build/Cmake -B /workspace/valgrind/build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DENABLE_TOOLS=ON -DENABLE_WXWIDGETS=OFF -DENABLE_SANITIZERS=OFF -DENABLE_COVERAGE=OFF -DENABLE_STATIC_LIBS=OFF -DENABLE_SHARED_LIBS=ON
cmake --build /workspace/valgrind/build --parallel 4 --target iccDumpProfile iccBenchApply
valgrind --tool=memcheck --error-exitcode=86 --leak-check=full --show-leak-kinds=all /workspace/valgrind/build/Tools/IccDumpProfile/iccDumpProfile -v 1 /workspace/iccDEV/Testing/sRGB_v4_ICC_preference.icc
valgrind --tool=helgrind --error-exitcode=86 /workspace/valgrind/build/Tools/IccBenchApply/iccBenchApply -pixels 512 -repeats 1 -threads 1,2 1 /workspace/iccDEV/Testing/sRGB_v4_ICC_preference.icc 140
```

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
| `Dockerfile` | Pinned Ubuntu unified image for runtime, MCP, and maintainer checks, with Clang/LLVM 22 defaults, a Clang 21 pair for the packaged AFL++ LLVM plugin, GCC 15.2+, sanitizer, debugger, fuzzing, git, curl, and GitHub CLI tooling. Published tags are native `linux/amd64` and `linux/arm64` manifests; Docker Desktop on Apple Silicon selects `linux/arm64`. | Follow the container maintainer preflight in \ref md_docs_2regression-container "the regression container guide" before publishing. Consumer workflows select `latest`, `ci-qa-pr-docker-testing`, `ci-publish-colourbill-ctrl`, an immutable SHA, or a release tag. |

Local development builds may use Docker's build cache to shorten edit and test
cycles. When a maintainer requests a final pre-push container preflight, run
it with `--no-cache` so the
published dependency envelope is still verified from the canonical base.

For reproducible maintainer checks, pass the immutable SHA tag to
`ci-iccdev-tool-tests.yml`; use `latest` only for the current `master`
baseline and a release tag for a released image.

## Python Wheel Validation

The comprehensive `_build-matrix.yml` caller uses Python 3.14 for its standard
Ubuntu build and full Windows build. To reduce runner demand and avoid
capacity failures, `ci-qa-pr` temporarily pauses the standard macOS Python
3.14 build and macOS Debug CTests (#3293). Its single macOS runner executes
Clang Release CTests. The separate wheel jobs are unchanged.
Using Python 3.14 extends routine build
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
share `.github/scripts/build-python-wheels.sh`, using Python 3.13 to drive
cibuildwheel 4.x (`>=4.4,<5`) for five platform lanes and 28 CPython 3.11-3.14 wheels.
Both callers run the installed-wheel `not parity` unit suite without native
build artifacts. Every wheel target requires binary NumPy wheels for those
tests. Primary CI retains native parity and isolated
sdist tests, fails on empty test collection, and disables wheel artifact
upload for the shared matrix. Release CI enables explicitly named artifacts and validates every
expected wheel before release upload. CMake and CPack still own
the native tool and runtime packages; the Python wheels bundle the portable
core and do not depend on those package generators.
For interim GitHub wheels, Python packaging PR gates, merge criteria, and production PyPI release
steps, see [Python packaging PR, merge, and production release](python-packaging-release.md).

## vcpkg Consumers

The `ports/iccdev/` overlay port builds core static libraries and CLI tools.
It disables image tools. Use the full source manifests for `iccHeifDump`.
The pinned vcpkg registry baseline is the `builtin-baseline` in the root
`vcpkg.json`. Keep the root and `Build/Cmake` manifests and the `hello-iccdev`
registry configuration synchronized when updating it; the vcpkg CI bootstrap
steps read the root manifest. The overlay port manifest intentionally has no
registry baseline.

The overlay pins the iccDEV source archive separately in
`ports/iccdev/portfile.cmake`. A source refresh at the same iccDEV version
increments `port-version`. If your manifest overrides `iccdev`, match the
overlay's `version#port-version` pair, as in `examples/hello-iccdev/vcpkg.json`.
The Windows CI jobs use `VCPKG_ICCDEV_SOURCE` to build the checkout. To test
the archive and its SHA-512, unset that variable and install the port in a
fresh tree with binary cache restoration disabled for `iccdev`.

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
