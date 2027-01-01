#!/usr/bin/env bash
# Copyright (c) International Color Consortium.
# SPDX-License-Identifier: BSD-3-Clause
# See LICENSE.md for the complete license text.

set -euo pipefail

# Require the same installed-wheel tests and binary NumPy on every platform.
export CIBW_BEFORE_TEST='python -m pip install --only-binary=numpy "pytest>=9.0.3,<10" "numpy>=1.23,<3"'
export CIBW_TEST_COMMAND='python -m pytest --rootdir "{project}" --import-mode=importlib "{project}/python/tests" -v --tb=short -m "not parity"'

unset ICCDEV_BUILD_DIR ICCDEV_ALLOW_DEBUG_PYTHON_LIB || true
if [[ "$WHEEL_PLATFORM" == macos && "$(uname -m)" != arm64 ]]; then
  echo "::error::macOS release wheels require an Apple Silicon host"
  exit 1
fi
bash .github/scripts/check-workflow-cache-policy.sh .github/workflows/_build-python-wheels.yml
python -m pip install "cibuildwheel>=3.4,<4" "twine>=5,<8" "pytest>=9.0.3,<10" "PyYAML>=6,<7"
python -m pytest --rootdir . --import-mode=importlib \
  .github/tests/test_python_release_wheels.py .github/tests/test_python_test_collection.py \
  .github/tests/test_wasm_workflow.py -q
mkdir -p wheelhouse
python -m cibuildwheel python --platform "$WHEEL_PLATFORM" --print-build-identifiers > wheelhouse/build-identifiers.txt
python -m cibuildwheel python --platform "$WHEEL_PLATFORM" --output-dir wheelhouse
python .github/scripts/validate-python-release-wheels.py wheelhouse --identifiers wheelhouse/build-identifiers.txt --lane "$WHEEL_LANE"
python -m twine check wheelhouse/*.whl
