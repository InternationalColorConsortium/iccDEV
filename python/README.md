# iccdev - Python Bindings for RefIccMAX

Python bindings for the [RefIccMAX (iccDEV)](https://github.com/InternationalColorConsortium/iccDEV)
ICC color profile library, built with [Cython](https://cython.org/).

## Features

- **Read ICC profiles** - open and inspect ICC v2/v4/v5 (iccMAX) profile headers
- **In-memory validation** - validate bytes or files with native status and report
- **Color transforms** - build multi-profile CMM pipelines and apply pixel transforms
- **Thread-safe apply** - create per-thread apply handles for concurrent use
- **NumPy zero-copy** - `apply_ndarray()` for high-performance bulk transforms
- **CLI-backed conversion helpers** - XML/JSON/blob conversion, profile dump,
  round-trip diagnostics, and HEIF ICC inspection aligned with the native iccDEV tools
- **Pythonic API** - context managers, enums, exceptions, type hints (PEP 561)
- **Exception hierarchy** - `IccError` -> `IccProfileError`, `IccCmmError`
- **Immutable headers** - `IccProfileHeader` as hashable NamedTuple with computed properties

## Installation

The alpha `iccdev` package is published on
<a href="https://pypi.org/project/iccdev/">PyPI</a>. Install the core package
on a supported CPython 3.11-3.14 platform:

```bash
python -m pip install iccdev
```

For the NumPy examples below, install the optional extra:

```bash
python -m pip install "iccdev[numpy]"
```

PyPI currently publishes binary wheels, not a source distribution. If no
compatible wheel is available, install from the repository or a local checkout.
This compiles the extension, so a C++17 compiler is required:

```bash
python -m pip install "iccdev[numpy] @ git+https://github.com/InternationalColorConsortium/iccDEV.git#subdirectory=python"
```

Rolling [Latest Build releases](https://github.com/InternationalColorConsortium/iccDEV/releases/latest)
also provide exact-tag wheel URLs for reproducible installation. `cp313` means
CPython 3.13; `win_amd64` is Windows x64, `win_arm64` is Windows ARM64, and
macOS wheels target Apple Silicon (`arm64`). Linux provides
`manylinux` for glibc and `musllinux` for musl on x86_64/aarch64. Wheels
contain the core library and type stubs; CLI-backed helpers still need the
native tool bundle.

### From source (development)

```bash
git clone https://github.com/InternationalColorConsortium/iccDEV.git
cd iccDEV/python
pip install -e ".[dev]"
```

For a checkout build, `setup.py` looks for a pre-built IccProfLib2 static
library under `ICCDEV_BUILD_DIR` (default `Build/`). If none is found, it
compiles the portable library sources into the extension.
On Windows, normal release Python builds only link against release
`IccProfLib2-static.lib`; Debug CRT libraries such as
`IccProfLib2-staticd.lib` are rejected unless using a debug Python build or
setting `ICCDEV_ALLOW_DEBUG_PYTHON_LIB=1`. When `ICCDEV_BUILD_DIR` is set, that
build tree is authoritative; setup does not fall back to Release libraries from
other checkout-local build directories.

The core `IccProfile` and `IccCmm` APIs do not require iccDEV command-line
tools at runtime. The XML, JSON, dump, and round-trip helper functions are
CLI-backed; set `ICCDEV_TOOLS_DIR`, `ICCDEV_BUILD_DIR`, or `PATH` so Python can
find `iccToXml`, `iccFromXml`, `iccToJson`, `iccFromJson`, `iccDumpProfile`,
`iccRoundTrip`, and `iccHeifDump`.

Source distributions require Cython at build time.  The project intentionally
does not ship a generated `_iccdev.cpp`; reproducible builds regenerate the C++
extension source from `iccdev/_iccdev.pyx` using the Cython version declared in
`pyproject.toml`.  The `sdist` command vendors `IccProfLib` automatically so a
source distribution can build outside a repository checkout even when the local
checkout also has a pre-built `ICCDEV_BUILD_DIR`.

## Requirements

- Python >= 3.11
- C++17 compiler (MSVC, GCC, or Clang) - only for source builds
- NumPy >= 1.23,<3 (optional, for `apply_ndarray()`)
- Cython >= 3.0,<3.4 - only for source distribution builds

## Quick Start

```python
import iccdev
import numpy as np

# Read a profile
with iccdev.IccProfile("sRGB.icc") as profile:
    hdr = profile.header
    print(f"Version: {hdr.version_string}")
    print(f"Color space: {hdr.color_space_name}")
    print(f"PCS: {hdr.pcs_name}")
    print(f"Device class: {hdr.device_class_name}")
    print(f"Platform: {hdr.platform_name}")

# Convenience functions
p = iccdev.open_profile("sRGB.icc")      # lazy open
p = iccdev.read_profile("sRGB.icc")      # full read
validation = iccdev.validate_profile_file("sRGB.icc")
print(validation.status.name, validation.report)

# Apply a color transform
with iccdev.IccCmm() as cmm:
    cmm.attach("input.icc", intent=iccdev.Intent.Perceptual)
    cmm.attach("output.icc")
    cmm.begin()

    # Single pixel
    result = cmm.apply([0.5, 0.3, 0.1])

    # Multiple pixels (Python lists)
    results = cmm.apply_multi([[0.5, 0.3, 0.1], [1.0, 0.0, 0.0]])

    # NumPy zero-copy (fastest path)
    pixels = np.array([[0.5, 0.3, 0.1]], dtype=np.float32)
    out = cmm.apply_ndarray(pixels)  # returns np.ndarray

    # Thread-safe apply handle
    apply_handle = cmm.get_apply()
    result = apply_handle.apply([0.5, 0.3, 0.1])

# CLI-backed ICC XML/JSON/blob conversion and diagnostics
xml_text = iccdev.icc_to_xml("sRGB.icc")
xml_blob = iccdev.icc_from_xml(xml_text)
json_text = iccdev.icc_to_json(xml_blob)
json_blob = iccdev.icc_from_json(json_text)
print(iccdev.dump_profile(json_blob))
print(iccdev.round_trip("sRGB.icc"))
print(iccdev.heif_dump("image.heic"))
```

### Use an embedded bi-spectral profile

From the checkout root, extract the ICC profile from the four-pixel grayscale
fixture with the native TIFF tool on your PATH:

```sh
iccTiffDump Testing/Spectral/bispectral/gray-bs0004.tif gray-bs0004.icc
```

In Python, read the profile's spectral PCS and select it as the CMM
destination. The fixture maps one normalized grayscale value to four
bi-spectral values for two incident and two reflected wavelengths.

```python
import struct
import iccdev

with iccdev.IccProfile("gray-bs0004.icc") as profile:
    header = profile.header

# The endpoints in spectral_range and bi_spectral_range are binary16 bits.
for axis in (header.spectral_range, header.bi_spectral_range):
    start, end = struct.unpack(">ee", struct.pack(">HH", axis["start"], axis["end"]))
    print(start, end, axis["steps"])  # 400.0, 700.0, 2 on each axis

with iccdev.IccCmm(dst_space=header.spectral_pcs) as cmm:
    cmm.attach("gray-bs0004.icc", intent=iccdev.Intent.AbsoluteColorimetric,
               lut_type=iccdev.LutType.Spectral)
    cmm.begin()
    print(cmm.apply([1.0]))  # approximately [1.0, 0.0, 0.1, 1.0]
```

## Exception Handling

Treat ICC profiles as untrusted input and handle library errors explicitly:

```python
import iccdev

try:
    with iccdev.IccProfile("input.icc") as profile:
        print(profile.header.version_string)
except iccdev.IccProfileError as exc:
    print(f"profile load failed: {exc}")

try:
    with iccdev.IccCmm() as cmm:
        cmm.attach("input.icc")
        cmm.attach("output.icc")
        cmm.begin()
        pixel = cmm.apply([0.5, 0.5, 0.5])
except iccdev.IccCmmError as exc:
    print(f"CMM failed: {exc.status_name} ({exc.status})")
```

## API Reference

### Classes

| Class | Description |
|-------|-------------|
| `IccProfile` | Read/open ICC profiles, inspect header |
| `IccCmm` | Color Management Module - build & apply transforms |
| `IccApply` | Thread-safe per-thread apply handle |
| `IccProfileHeader` | Immutable NamedTuple snapshot of profile header |

### Exceptions

| Exception | Description |
|-----------|-------------|
| `IccError` | Base exception for all ICC errors |
| `IccProfileError` | Profile open/read/header errors |
| `IccCmmError` | CMM pipeline errors (attach, begin, apply) |

### Enums

| Enum | Description |
|------|-------------|
| `ColorSpace` | ICC color space signatures (RGB, CMYK, Lab, XYZ, Gray, CLR1-CLR15, ...) |
| `ProfileClass` | Profile classes (Input, Display, Output, Link, Abstract, ...) |
| `RenderingIntent` | Perceptual, RelativeColorimetric, Saturation, AbsoluteColorimetric |
| `Intent` | Short alias for `RenderingIntent` |
| `Interpolation` | Linear, Tetrahedral |
| `LutType` | Color, NamedColor, Preview, Gamut, BPC, ... |
| `CmmStatus` | CMM operation status codes |

### Functions

| Function | Description |
|----------|-------------|
| `sig_to_str(sig)` | Convert 4-byte ICC signature to ASCII string |
| `open_profile(path)` | Open profile lazily (shortcut for `IccProfile(path)`) |
| `read_profile(path)` | Read profile fully into memory |
| `validate_profile(bytes)` | Validate ICC bytes and return status plus report |
| `validate_profile_file(path)` | Validate an ICC file and return status plus report |
| `icc_to_xml(profile)` | Convert ICC path or bytes to XML text using `iccToXml` |
| `icc_from_xml(xml)` | Convert XML text/path/bytes to ICC profile bytes using `iccFromXml`; sidecars disabled by default |
| `icc_to_json(profile)` | Convert ICC path or bytes to JSON text using `iccToJson` |
| `icc_from_json(json)` | Convert JSON text/path/object to ICC profile bytes using `iccFromJson`; file imports disabled by default |
| `dump_profile(profile, mode="ALL")` | Run `iccDumpProfile` for an ICC path or bytes |
| `round_trip(profile)` | Run `iccRoundTrip` for an ICC path or bytes |
| `heif_dump(image, output_dir=None)` | Report HEIF ICC properties and optionally extract raw profiles |
| `find_tool(tool)` | Resolve a supported iccDEV command-line tool |
| `available_tools()` | Return discovered CLI-backed helper tools |

For trusted local documents that need sidecar files, pass
`allow_file_includes=True` to `icc_from_xml` or
`allow_file_imports=True` to `icc_from_json`. Both options require a boolean.
These helpers require matching native tools that recognize the import-policy
flags; older iccDEV binaries fail the conversion rather than ignoring them.

### IccProfile

```python
profile = iccdev.IccProfile("profile.icc", lazy=True)

# Header (immutable NamedTuple, cached after first access)
hdr = profile.header
hdr.version_string       # e.g., "4.3.0"
hdr.color_space_name     # e.g., "RGB"
hdr.pcs_name             # e.g., "Lab"
hdr.device_class_name    # e.g., "Display"
hdr.rendering_intent_name
hdr.platform_name

# Enum properties
profile.color_space      # ColorSpace enum
profile.pcs              # Profile Connection Space
profile.device_class     # ProfileClass enum
profile.version_string   # shortcut
profile.is_v5            # True if iccMAX (v5.x)
```

Current limitation: `IccProfile` exposes profile lifecycle and header metadata.
Tag-level structured access through the Cython profile object, CMM environment
variables, named color lookup, and gamut diagnostics are planned API parity
extensions. Use the CLI-backed helpers for XML/JSON conversion, profile bytes,
profile dump output, and round-trip diagnostics.

### CLI-backed XML/JSON/blob helpers

```python
import iccdev

profile_bytes = open("sRGB.icc", "rb").read()

xml_text = iccdev.icc_to_xml(profile_bytes)
xml_roundtrip_bytes = iccdev.icc_from_xml(xml_text)

json_text = iccdev.icc_to_json(xml_roundtrip_bytes)
json_roundtrip_bytes = iccdev.icc_from_json(json_text)

with iccdev.IccProfile("sRGB.icc") as original:
    print(original.header.version_string)

with open("roundtrip.icc", "wb") as out:
    out.write(json_roundtrip_bytes)

print(iccdev.dump_profile(json_roundtrip_bytes, "ALL"))
print(iccdev.round_trip("sRGB.icc"))
```

These helpers intentionally preserve native tool behavior instead of
re-implementing ICC XML/JSON serialization in Python. They run subprocesses
without a shell, raise `IccToolError` with command, exit code, stdout, and
stderr on failure, and discover tools in this order:

1. `ICCDEV_TOOLS_DIR`
2. `ICCDEV_BUILD_DIR`
3. `PATH`

## Build Layouts

Set `ICCDEV_BUILD_DIR` to link against a pre-built static IccProfLib.  The build
system searches common CMake layouts under `Build/` and `out/`, including:

- `Build/IccProfLib`
- `Build/IccProfLib/Release`
- `Build/IccProfLib/Debug`
- `out/vs2022-vcpkg/IccProfLib/Release`
- `out/ninja-vcpkg-debug/IccProfLib`
- `out/ninja-vcpkg-release/IccProfLib`

If no pre-built static library is found, the extension compiles the portable
vendored IccProfLib sources inline. The optional AVX2 and AVX-512 translation
units remain CMake-managed because they require architecture-specific compiler
flags and are not valid in universal or non-x86 source builds.

## Wheel Compatibility Policy

CI builds and tests Linux, macOS, and Windows wheels with cibuildwheel for
CPython 3.11-3.14.  Linux wheels should follow the active manylinux policy
selected by cibuildwheel.  `musllinux_i686` and `win32` are intentionally
skipped; Windows builds require an MSVC C++17 toolchain.

## Maintainer release workflow

For Python packaging pull requests, merge criteria, and production PyPI release
steps, see [Python packaging PR, merge, and production release](../docs/python-packaging-release.md).
Do not publish artifacts from a PR branch; production artifacts must be rebuilt
from the maintainer-selected release commit or tag.

### IccCmm

```python
cmm = iccdev.IccCmm()

# Attach profiles
cmm.attach("profile.icc",
    intent=iccdev.Intent.Perceptual,
    interp=iccdev.Interpolation.Linear,
    lut_type=iccdev.LutType.Color,
    use_d2b=True,
    use_bpc=False,
)
cmm.attach_profile(...)  # backward-compatible alias

cmm.begin()

# Properties (available after begin())
cmm.src_space       # Source ColorSpace
cmm.dst_space       # Destination ColorSpace
cmm.src_channels    # Number of source channels
cmm.dst_channels    # Number of destination channels
cmm.is_ready        # True if initialized

# Transform methods
cmm.apply(pixel)              # single pixel -> list[float]
cmm.apply_multi(pixels)       # list of pixels -> list[list[float]]
cmm.apply_ndarray(np_array)   # np.float32 array -> np.ndarray (zero-copy)

# Thread-safe handle
apply_handle = cmm.get_apply()
```

## Build Configuration

The `setup.py` searches for the IccProfLib2 static library in common build
output locations. Override the search path:

```bash
export ICCDEV_BUILD_DIR=/path/to/build/output
```

### Windows (MSVC)

```cmd
set ICCDEV_BUILD_DIR=C:\path\to\Build
pip install -e ".[dev]"
```

### macOS

```bash
# Requires Xcode CLT or full Xcode
export ICCDEV_BUILD_DIR=/path/to/Build
pip install -e ".[dev]"
```

### Linux (WSL2)

```bash
export ICCDEV_BUILD_DIR=/tmp/iccdev-build
pip install -e ".[dev]" --break-system-packages
```

## Testing

```bash
python -m pytest --rootdir . --import-mode=importlib python/tests -v -m "not parity"
```

Native parity tests cover profile headers and CMM operations, XML and JSON
conversion, profile dumps, round trips and invalid HDR ColorSpace profiles.
From the repository root, point the tests at the matching CMake build.

```bash
export ICCDEV_BUILD_DIR=/path/to/Build
python -m pytest --rootdir . --import-mode=importlib python/tests -v -rs -m parity
```

Check the skip reasons. Tests can skip when a required tool or profile is
missing. Tool discovery checks configured directories, common build paths
and `PATH`. For HDR cases, compare the converter diagnostic with Python's
validation report for the saved profile. See `tests/test_xml_json_parity.py`.

Wheel tests select `-m "not parity"`. For a non-editable installation, set
`ICCDEV_REQUIRE_INSTALLED_PACKAGE=1` to reject imports from this checkout.

## Type Checking

The package ships PEP 561 type stubs (`py.typed` + `_iccdev.pyi`).
Works with mypy, pyright, and IDE autocompletion.

## License

BSD 3-Clause - same as the parent RefIccMAX project. See [LICENSE.md](LICENSE.md).
