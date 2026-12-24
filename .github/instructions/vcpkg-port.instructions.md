---
applyTo: "ports/**"
---

# vcpkg Port - Auto-Loaded Instructions

## Port Structure

```
ports/iccdev/
|-- portfile.cmake   - Build logic and feature flags
|-- usage            - CMake consumption hint printed by vcpkg
`-- vcpkg.json       - Port manifest (version, port-version, deps, features)
```

## Architecture Decisions

### Static-Only Build
The port builds static libraries only (`ENABLE_SHARED_LIBS=OFF`).
IccProfLib has incomplete `__declspec(dllexport)` annotations (308 partial
uses across 43 headers), and IccXML has zero export annotations.
`CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS=ON` crashes the MSVC linker with access
violation (0xC0000005) due to the massive symbol table (~15,000 symbols).

### Core-Only Tools
Image-dependent tools (IccTiffDump, IccJpegDump, IccPngDump,
IccSpecSepToTiff, IccApplyProfiles) are excluded. Static linking of
libtiff/libpng/libjpeg causes transitive dependency failures across
platforms (e.g., deflate, lzma, jpeg symbols unresolved on Linux).

### wxWidgets Disabled
wxProfileDump GUI is excluded (`ENABLE_WXWIDGETS=OFF`) - the port
targets library consumers and headless CLI usage.

## Upstream CMake Options

The port no longer applies source-time string patches. Upstream CMake exposes
the package switches used by vcpkg:

- `ENABLE_ICCXML`
- `ENABLE_ICCJSON`
- `ENABLE_TOOLS`
- `ENABLE_IMAGE_TOOLS`
- `ENABLE_CMM_TOOLS`
- `ENABLE_IIS_TOOLS`
- `ENABLE_WXWIDGETS`

## Local Source Mode

For Windows CI and development, the portfile supports a local source mode:

```powershell
$env:VCPKG_ICCDEV_SOURCE = 'C:\path\to\iccDEV'
$env:VCPKG_KEEP_ENV_VARS = 'VCPKG_ICCDEV_SOURCE'
```

**Critical**: vcpkg sanitizes environment variables before running portfile
CMake. The `VCPKG_KEEP_ENV_VARS` setting is mandatory to whitelist custom
env vars through the sandbox.

Without local source mode, the portfile falls back to `vcpkg_from_github` with
an immutable `REF` commit and matching `SHA512`. Refresh both together.

## Features

| Feature | Default | CMake Option | Dependencies |
|---------|---------|-------------|-------------|
| `tools` | OFF | `ENABLE_TOOLS` | nlohmann-json |
| `xml` | OFF | `ENABLE_ICCXML` | libxml2 |
| `json` | OFF | `ENABLE_ICCJSON` | nlohmann-json; also builds IccConnect |

The core port always enables `ICC_USE_ZLIB=ON` and declares `zlib` as a direct
dependency. Keep zlib synchronized in the root `vcpkg.json`,
`Build/Cmake/vcpkg.json`, and `ports/iccdev/vcpkg.json`. The
`examples/hello-iccdev/vcpkg.json` manifest consumes the `iccdev` port and must
not duplicate its transitive dependencies.

## Installed Artifacts

- **Headers**: `include/RefIccMAX/IccProfLib2/*.h`
- **Libraries**: `lib/IccProfLib2-static.lib` plus feature libraries, including `IccConnect2-static` when JSON/tools are enabled
- **CMake config**: `share/RefIccMAX/RefIccMAXConfig.cmake`
- **Tools**: installed only with the `tools` feature; XML/JSON conversion
  tools are copied only when their matching feature is enabled
- **CMM DLL**: not supplied by this static-only overlay; use the separate
  Windows CMake runtime package for `IccDEVCmm.dll`

## CI Workflow

`ci-vcpkg-ports.yml` validates the port on Windows 2022 with the
`x64-windows` triplet and MSVC. vcpkg installation is Windows-only in this
repository.

The overlay job checks the header directory, four static libraries, the CMake
package configuration and eight CLI executables. It runs `iccBenchApply` on
`Testing/sRGB_v4_ICC_preference.icc`. The manifest job builds and runs a
separate consumer.

## Version Bumps

1. For a new upstream release, update `version` in `ports/iccdev/vcpkg.json`
   and reset `port-version`.
2. For a source refresh at the same upstream version, increment only
   `port-version` in that manifest.
   When the overlay revision changes, pin `version#port-version` in
   `examples/hello-iccdev/vcpkg.json` and the generated manifest in
   `.github/workflows/ci-vcpkg-ports.yml`.
3. For dependency changes, synchronize the root, `Build/Cmake`, and overlay
   port manifests, then increment `"port-version"`.
4. Pin the full commit in `REF` and set `SHA512` to the hash of its GitHub
   source archive in `ports/iccdev/portfile.cmake`. Verify the download before
   recording the hash.
5. For a vcpkg registry baseline update, synchronize `vcpkg.json`,
   `Build/Cmake/vcpkg.json`, `examples/hello-iccdev/vcpkg-configuration.json`,
   `.github/workflows/ci-vcpkg-ports.yml`, `.github/workflows/vcpkg-packages.yml`
   and the baseline in `docs/build.md`.
   The overlay port manifest intentionally does not carry a registry baseline.
6. Test the checkout with `VCPKG_ICCDEV_SOURCE` and `VCPKG_KEEP_ENV_VARS`
   as described above. For source refreshes, also verify the archive using
   the [Windows port pin check](../skills/vcpkg-export-consumer-debug/SKILL.md#port-pin-check).
