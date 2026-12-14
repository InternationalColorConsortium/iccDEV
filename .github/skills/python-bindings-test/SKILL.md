# Python Bindings Build and Test

Choose the checks that cover the change. Start at the repository root in
an isolated Python environment. Reuse a matching build and installation.

## Native bindings and CLI parity

For a fresh build on Unix, the following example uses `Build/`. Set
`ICCDEV_BUILD_DIR` before installation so both the extension and the tests
can use the build. See `python/README.md` for platform-specific setup.

```bash
cmake -S Build/Cmake -B Build -DCMAKE_BUILD_TYPE=Release -DENABLE_TOOLS=ON
cmake --build Build --parallel
export ICCDEV_BUILD_DIR="$PWD/Build"
python -m pip install "./python[dev]"
python -c "import iccdev._iccdev as m; print(m.__file__)"
```

Use the installed-package guard below for non-editable installs. Omit it
when intentionally testing an editable checkout.

```bash
ICCDEV_REQUIRE_INSTALLED_PACKAGE=1 python -m pytest --rootdir . --import-mode=importlib python/tests -rs --tb=short -m "not parity"
ICCDEV_REQUIRE_INSTALLED_PACKAGE=1 python -m pytest --rootdir . --import-mode=importlib python/tests -rs --tb=short -m parity
```

- Choose `-m parity` for native profile and CMM comparisons or CLI-backed
  helpers. Add `-k cli_blob_helpers` for the XML and JSON helper test or
  `-k invalid_hdr_color_space` for the HDR rejection cases.
- Check the selected tools and inputs in `python/tests/parity_helpers.py`.
  Generate missing profiles only when the selected cases need them.
- Review skip reasons. Empty collection fails CI. For a diagnostic mismatch,
  follow `.github/prompts/debug-python-bindings.prompt.md`.

## Packaging changes

For linkage changes, check the pre-built static library and the portable
sdist in separate environments. Verify zlib linkage where enabled and
exclude the CMake-only AVX2 and AVX-512 sources from inline builds. Check
that importing the installed package works without runtime setuptools.

For wheel or workflow changes, follow `docs/python-packaging-release.md`
for the regression tests, installed-wheel suite and independent inventory
checks. For release wheels, verify the macOS build runs before desktop CMake
and the reusable workflow schedules only Linux and Windows. Use `--lane`
with the CI identifiers or `--release` for the complete
downloaded set. Verify checksums and provenance separately. A local check
does not authorize dispatch or publication.
