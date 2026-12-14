# Debug Python/Cython Bindings

Identify the failing revision, platform, Python interpreter and test.
Compare the first failure with the last passing run for the same inputs.
Use `.github/skills/python-bindings-test/SKILL.md` for setup and test selection.

## Check the installation

From the repository root, use the interpreter that ran the test.

```bash
python -m pip show iccdev
python -c "import sys, iccdev, iccdev._iccdev as m; print(sys.executable, iccdev.__version__, m.__file__)"
```

- If installation failed, read the first compiler or linker error. Check
  the headers, target architecture and library paths named there.
- For an import failure, compare the extension and interpreter architectures.
  Check runtime dependencies and zlib linkage for `deflateInit_` errors.
- If results differ across machines, compare the loaded extension, native
  tool paths and build options. Verify which library was linked before
  reinstalling. A symptom alone rarely identifies a cause.

## Trace a parity failure

Use `-rs` to distinguish skipped tests from successful comparisons. For a
CLI helper failure, check which profile and tools were selected. Trace the
XML and JSON conversions separately. Compare the helper and native tool
output for the same input before editing an assertion.

For an HDR failure, check the same fixture stem in XML and JSON. Compare
the converter exit, saved file, Python validation status and reported field.

```bash
git log -p -- IccProfLib/IccTagBasic.cpp python/iccdev/cli.py python/tests/test_xml_json_parity.py
```

## Wheel or release failure

Check the failing lane and Python ABI at the tested revision. For macOS
release wheels, inspect the `macos` job in `ci-latest-release.yml`. Other
wheel jobs use `_build-python-wheels.yml`. Both run
`.github/scripts/build-python-wheels.sh`. See `docs/python-packaging-release.md`
for workflow tests, artifact validation and release controls.
