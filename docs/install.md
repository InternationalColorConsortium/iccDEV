# Install iccDEV

| Method | Command |
|--------|---------|
| **NPM** | `npm install iccdev` |
| **Homebrew** | `brew install iccdev` |
| **Docker Pull** | `docker pull ghcr.io/internationalcolorconsortium/iccdev:latest` |
| **Docker Run** | `docker run -it ghcr.io/internationalcolorconsortium/iccdev:latest` |

For step-by-step use of the prebuilt tools and the Python, MATLAB,
WebAssembly, and MCP interfaces, see [Using iccDEV](using-iccdev.md).

## Docker Quick Verification

```bash
# Expect one 540-byte ICC profile and proflib_parse=ok
docker run --rm ghcr.io/internationalcolorconsortium/iccdev:latest \
  iccHeifDump .github/ci/test-data/heif/valid-prof.heic

# Round-trip a profile
docker run --rm ghcr.io/internationalcolorconsortium/iccdev:latest \
  iccRoundTrip Testing/sRGB_v4_ICC_preference.icc

# Dump profile header
docker run --rm ghcr.io/internationalcolorconsortium/iccdev:latest \
  iccDumpProfile -v Testing/sRGB_v4_ICC_preference.icc
```

Run each tool without arguments for usage help.

Maintainers using the sanitizer and QA image should follow
[Maintainer regression container](regression-container.md).

## Build Instructions

For native HEIF inspection, install `pkg-config libheif-dev` on Ubuntu,
`pkgconf libheif` with Homebrew, or `mingw-w64-ucrt-x86_64-libheif` in
MSYS2 UCRT64 before configuring CMake. The full Windows vcpkg manifests
include `libheif`. The core-only vcpkg overlay excludes image tools.

Build instructions are available in [Build](build.md). The WebAssembly/NPM
package is documented in
[Build/Cmake/wasm-package/README.md](https://github.com/InternationalColorConsortium/iccDEV/blob/master/Build/Cmake/wasm-package/README.md).
