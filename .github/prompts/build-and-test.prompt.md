# Build & Test iccDEV

Select the examples that cover the change on the requested platforms. Reuse
matching builds and call out skipped coverage. See `docs/testing.md`.

Do not create a script, CTest, or other test file without explicit maintainer
direction. Reuse the existing CI and Testing entry points, with direct CLI
commands and unaltered tool output and exit status.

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
  `(cd Testing && sh CreateAllProfiles.sh)` when generated profiles are
  needed. See `Testing/README.md` for prerequisites.
- For a defect, run the affected iccDEV command line executable directly on a
  durable input. Preserve its raw output and exit status.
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
