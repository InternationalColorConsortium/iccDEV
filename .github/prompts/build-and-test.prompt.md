# Build & Test iccDEV

Select the examples that cover the change on the requested platforms. Reuse
matching builds and call out skipped coverage. See `docs/testing.md`.

## Quick build and profile check on Ubuntu

From the repository root, use a matching build or configure a new one.
The sample profile is tracked, so this check needs no profile generation.

```bash
CC=clang CXX=clang++ cmake -S Build/Cmake -B out/debug -DCMAKE_BUILD_TYPE=Debug -DENABLE_TOOLS=ON
cmake --build out/debug --parallel
out/debug/Tools/IccDumpProfile/iccDumpProfile -v Testing/sRGB_v4_ICC_preference.icc
out/debug/Tools/IccRoundTrip/iccRoundTrip Testing/sRGB_v4_ICC_preference.icc
```

## Select additional checks

- For generated profiles, put the selected build's tool directories on
  `PATH` using absolute paths. From the repository root, run
  `(cd Testing && sh CreateAllProfiles.sh && sh RunTests.sh)` when the
  full script suite is relevant. See `Testing/README.md` for prerequisites.
- For CTest selection, use `docs/ctest.md`. Check which tests are registered
  for the platform and build options.
- For compiler options and instrumentation, see `docs/build.md` and
  `.github/instructions/build-system.instructions.md`. List available presets
  with `(cd Build/Cmake && cmake --list-presets)`.
- For WASM, follow `.github/skills/wasm-build-test/SKILL.md` for module
  staging, smoke checks and profile parity.

## vcpkg Port Build

Build and install the core libraries + tools via vcpkg overlay:

```bash
# Set local source mode (avoids GitHub API download)
export VCPKG_ICCDEV_SOURCE=$(pwd)
export VCPKG_KEEP_ENV_VARS=VCPKG_ICCDEV_SOURCE

# Install
vcpkg install iccdev \
  --overlay-ports=ports \
  --triplet x64-linux \
  --classic

# Verify
vcpkg list | grep iccdev
```

This builds static libraries, feature-selected tools, and the CMake config.
See `ports/iccdev/portfile.cmake` for the full build configuration.

## Coverage

See `docs/code-coverage.md` for separate build directories, matched LLVM
tools, profile collection and report interpretation.
