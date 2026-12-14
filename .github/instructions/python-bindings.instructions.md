---
applyTo: "python/**"
---

# Python/Cython Bindings -- Path-Specific Instructions

## Where to look

- `IccProfLib/IccWrapper.h` and `IccWrapper.cpp` expose the C interface.
- `python/iccdev/` contains Cython declarations (`cicc_wrapper.pxd`), bindings
  (`_iccdev.pyx`), type stubs (`_iccdev.pyi`) and CLI helpers (`cli.py`).
- `python/setup.py` selects native sources or a pre-built library.
  `python/pyproject.toml` defines build dependencies and wheel settings.
- `python/tests/parity_helpers.py` locates profiles and tools.
  `test_proflib_parity.py` and `test_xml_json_parity.py` exercise them.

## Two Build Modes

### 1. Pre-built library (faster, recommended for development)

```bash
export ICCDEV_BUILD_DIR="$PWD/Build"
python -m pip install -e "./python[dev]"
```

Links against `libIccProfLib2-static.a` (or `libIccProfLib2-staticd.a` for Debug builds)
found in `$ICCDEV_BUILD_DIR/IccProfLib/`. That archive is single-arch on macOS,
so set `ARCHFLAGS="-arch $(uname -m)"` when CPython is universal2; `setup.py`
fails closed if the link requests a slice that the archive lacks.

### 2. Inline compilation (portable, no pre-built library needed)

```bash
python -m pip install -e "./python[dev]"
```

If no static library is found in `ICCDEV_BUILD_DIR` (default: the repository
`Build/` directory), `setup.py`
compiles the portable IccProfLib `.cpp` files inline into the extension module.
Build distributable wheels with `python -m build`, which compiles from the
vendored sdist rather than from a checkout `Build/` archive.
The AVX2 and AVX-512 translation units remain CMake-managed because they need
architecture-specific flags and cannot be compiled in universal or non-x86
source builds.

## Test

Use `.github/skills/python-bindings-test/SKILL.md` for test selection and
installed-package checks. For changes to native diagnostics, compare the
actual exit, output file, validation status and reason in both XML and JSON
cases. Keep expectations specific to the violated field.

## Dependencies and Build Constraints

- Python 3.11+
- Cython >= 3.0,<3.4 for all source builds
- NumPy >= 1.23,<3 for array operations
- setuptools >= 77,<85 (PEP 639 license metadata)
- Dev extras: pytest, numpy, build, wheel, twine, cibuildwheel, setuptools

All GitHub Actions `pip install` lines for this package must use bounded
versions. Do not introduce unbounded build tools in workflows.

## API Overview

```python
import iccdev

# Profile operations
profile = iccdev.IccProfile("path/to/profile.icc")
header = profile.header

# CMM operations
cmm = iccdev.IccCmm()
cmm.attach("input.icc")
cmm.attach("output.icc")
cmm.begin()
```

## Key Implementation Details

- `_iccdev.pyx` wraps the C functions from `IccWrapper.h`, NOT the C++ classes directly
- Pointer lifecycle managed via Python `__dealloc__` (prevent double-free)
- Exception safety: C wrapper returns error codes; Cython translates to Python exceptions
- NumPy arrays used for pixel data in CMM transforms
- Source distributions require Cython and do not ship generated `_iccdev.cpp`
- `vendor_iccproflib.py` writes `vendor/IccProfLib/MANIFEST.sha256` for source evidence
- `setup.py` must keep pre-built library search paths in sync with test helpers
- Unix extensions linked against pre-built static IccProfLib must also link
  zlib when `ICC_USE_ZLIB` is enabled
- Run tests from the repository root with `--import-mode=importlib`; installed
  package validation must set `ICCDEV_REQUIRE_INSTALLED_PACKAGE=1` so tests fail
  if `iccdev` imports from the source checkout instead of site-packages.

## Common Pitfalls

- Verify `iccdev._iccdev.__file__` and the selected CLI paths before rebuilding.
  If a static library changed, rebuild the affected tools and reinstall the
  extension against that library.
- For `undefined symbol: deflateInit_`, check zlib linkage and runtime discovery.
- Check `Testing/` for the inputs the selected tests use. The CLI parity
  test starts with an RGB profile selected by `first_rgb_profile()`. The HDR
  rejection cases convert tracked XML and JSON directly.

- Current API is intentionally header/CMM focused. Tag-level reads, in-memory
  profile handles in the Cython object, CMM environment variables, named color
  lookup, and gamut diagnostics require explicit API additions with matching
  `.pyi` stubs and tests. XML/JSON/blob conversion, `iccDumpProfile`, and
  `iccRoundTrip` are exposed through CLI-backed helpers in `iccdev.cli`.

## Packaging and release

Follow `docs/python-packaging-release.md` for the shared workflow, independent
wheel inventory validation, checksums, provenance and publication controls.
Check `_build-python-wheels.yml` for wheel lanes and
`.github/scripts/build-python-wheels.sh` for the cibuildwheel pin.
The release `macos` job runs that script before desktop CMake.
Keep `python/pyproject.toml` and `python/iccdev/__init__.py` versions in sync.
Keep generated distributions, vendored build outputs and
virtual environments out of commits. Only publish authorized release builds
through the protected release workflow.
