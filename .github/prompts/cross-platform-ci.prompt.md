# Cross-Platform CI Debugging

Use this prompt when a CI workflow fails on one platform but passes on others.

## Quick Triage

### 1. Identify the Failing Step

```bash
# List recent runs with status
gh run list --repo InternationalColorConsortium/iccDEV --limit 10

# Get failed job logs
gh run view <RUN_ID> --repo InternationalColorConsortium/iccDEV --log-failed
```

### 2. Platform Matrix

| Workflow | Platform | Compiler | Key Differences |
|----------|----------|----------|-----------------|
| `ci-pr-action.yml` | ubuntu-latest orchestrator and delegated runners | Varies by selected lane | GCC tool gates, macOS Release LTO (Debug temporarily paused under #3237), path-scoped Debug ASAN/UBSAN on initial PR actions and optional Windows validation |
| `ci-codeql-security.yml` | ubuntu-latest | Clang | Maintainer-dispatched product C/C++ analysis; not a required PR check |
| `ci-pr-unix.yml` | ubuntu-latest, macos-latest | System GCC/Clang by default; GCC 15/Clang 22 selectable on Linux | Versioned compilers come from runner packages or signed APT repositories |
| `ci-qa-pr` via `_build-matrix.yml` | ubuntu-latest, macos-latest, Windows, container | Direct Unix CTests use Ubuntu GCC Release and Debug and macOS Clang Release | To avoid capacity failures, only Release CTests request a Mac. The standard macOS Python 3.14 build and Debug CTests are temporarily paused (#3293). |
| `ci-pr-win.yml` | windows-latest, windows-2022 | MSVC, ClangCL, MinGW UCRT64 | MSVC and ClangCL use Debug. MinGW uses Release on windows-2022. |
| `ci-sanitizer-tests.yml` | ubuntu-latest, windows-2025-vs2026 | N/A (shell tests) | Bash and PowerShell sanitizer-helper regressions |
| `ci-pr-wasm.yml` | ubuntu-latest | emcc | Release WASM PR parity gate |
| `ci-vcpkg-ports.yml` | windows-2022 | MSVC | Required vcpkg overlay port install + verify; Linux/macOS are manual diagnostics |

Preflight and the blocking Linux risk audit run once for every resolved
same-repository PR head, including synchronization, and must succeed for
`PR Summary` to pass. Changed paths and build scope do not skip these gates.
The automatic risk call disables the Windows audit, which remains available
through manual dispatch.

Native ARM64 Docker and wheel jobs retain a versioned Ubuntu ARM runner because
GitHub does not provide an `ubuntu-latest-arm` label.

### 3. Common Failure Categories

#### Compiler-Specific
```
# GCC vs Clang differences:
- GCC: stricter -Wmaybe-uninitialized (false positives in GCC, not Clang)
- Clang: stricter -Wunused-private-field
- MSVC: /W4 warnings differ significantly from -Wall -Wextra
- emcc: no POSIX signals, no threads, no filesystem access (virtual FS only)

# Fix: use compiler-specific pragmas or CMake generator expressions:
target_compile_options(target PRIVATE
  $<$<CXX_COMPILER_ID:GNU>:-Wno-maybe-uninitialized>
)
```

On macOS, a Release/LTO-only `dynamic_cast` failure across a dylib boundary is
an ABI signal, not a reason to weaken the test. Check that the polymorphic base
has an exported out-of-line key function and that explicitly instantiated
templates have matching `extern template` declarations in consumer headers.
Compare Release/LTO with Debug and inspect RTTI ownership with `nm -m`.

#### Sanitizer-Specific
```
# ASan: shadow memory requires 20TB virtual address space
#   - Docker/QEMU may not support this
#   - Use halt_on_error=0 for catch-and-continue
# TSan: conflicts with ASan (CMake enforces this)
# MSan: requires ALL linked libraries to be MSan-instrumented
#   - System libxml2/libtiff are NOT instrumented -> false positives
#   - May need to build deps from source with MSan
# UBSan: most portable, fewest false positives
```

#### WASM-Specific
```
# Emscripten quirks:
- No POSIX signals (alarm, sigsetjmp, sigaltstack)
- No shared libraries (-DENABLE_SHARED_LIBS=OFF required)
- No pkg-config -> must build libxml2 with CMake
- emsdk git tags != Emscripten SDK versions
- ASan and SAFE_HEAP are mutually exclusive
- -sINVOKE_RUN=0 is MANDATORY with -sMODULARIZE=1
```

#### Windows-Specific
```
# MSVC differences:
- vcpkg handles all dependencies (manifest mode)
- No LD_LIBRARY_PATH -> DLLs must be in PATH or same directory
- Local MATLAB reproductions use PowerShell and the repo\msvc build root;
  use MATLAB setenv for current-process variables, never shell export
- Native executable runs need the build-tree, vcpkg, compiler, and MinGW
  runtime directories on `PATH`
- PowerShell sanitizer: .github/scripts/sanitize.ps1
- Line endings: CRLF in PowerShell, bat, and cmd scripts; LF in docs, prompts,
  skills, CMake, YAML/JSON, Dockerfiles, and Unix scripts
- Path separators: backslash in build output
```

#### vcpkg Port-Specific
```
# vcpkg overlay port issues:
- VCPKG_ICCDEV_SOURCE env var stripped by vcpkg sandbox - need VCPKG_KEEP_ENV_VARS
- Same-version source refreshes change REF and SHA512 and increment port-version
- Match version#port-version in hello-iccdev and the ci-vcpkg-ports manifest
- VS-bundled vcpkg doesn't support --classic mode - use standalone clone
- Static-only build (no __declspec(dllexport)) - ENABLE_SHARED_LIBS=OFF
- IccDEVCmm PCH fails under Ninja - keep ENABLE_CMM_TOOLS=OFF in vcpkg
- Image tool dependencies stay out of vcpkg - keep ENABLE_IMAGE_TOOLS=OFF
```

#### Dependency Failures
```
# GitLab transient failures (libtiff, libxml2):
- Add retry logic: 3 attempts, 10s backoff
- Check: curl -sI https://gitlab.gnome.org | head -1

# Homebrew failures (macOS):
- brew update && brew install --overwrite <pkg>
- Check: brew doctor

# vcpkg failures (Windows):
- vcpkg update && vcpkg install
- Check: vcpkg list
```

## Reproduce Locally

### Ubuntu (local Clang build)
```bash
sudo apt install -y pkg-config libheif-dev libpng-dev libjpeg-dev libtiff-dev libxml2-dev \
  nlohmann-json3-dev cmake clang clang-tools build-essential
cd Build && cmake Cmake -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Debug
make -j"$(nproc)"
export PATH="$PWD/Tools/IccFromXml:$PATH"
cd ../Testing && ./CreateAllProfiles.sh
```

### Windows (local CTest presets)
```powershell
vcpkg integrate install
cd Build/Cmake
cmake --preset vs2022-x64-ctest
cmake --build ../../out/vs2022-x64-ctest --config Release -- /m /maxcpucount
ctest --preset vs2022-x64-ctest

$env:PATH = 'C:\msys64\ucrt64\bin;C:\msys64\usr\bin;' + $env:PATH
cmake --preset mingw-x64-ctest
cmake --build ../../out/mingw-x64-ctest --parallel
ctest --preset mingw-x64-ctest
```

### WASM (local build)
```bash
source /path/to/emsdk/emsdk_env.sh
# Build libxml2 for WASM first (see debug-wasm-build.prompt.md)
cd Build
emcmake cmake Cmake -DENABLE_SHARED_LIBS=OFF \
  -DCMAKE_BUILD_TYPE=Release
emmake make -j"$(nproc)"
```

## CI Log Patterns to Search

```bash
# Download and search logs
gh run view <RUN_ID> --repo InternationalColorConsortium/iccDEV --log > /tmp/ci.log

# Common error patterns
grep -n "error:" /tmp/ci.log | head -20          # Compiler errors
grep -n "FAILED" /tmp/ci.log | head -20           # CMake failures
grep -n "AddressSanitizer" /tmp/ci.log | head -5  # ASan findings
grep -n "runtime error:" /tmp/ci.log | head -5    # UBSan findings
grep -n "fatal:" /tmp/ci.log | head -5            # Git/linker fatal errors
grep -n "HTTP.*[45][0-9][0-9]" /tmp/ci.log        # Network failures
```
