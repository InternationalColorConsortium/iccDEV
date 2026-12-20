#!/usr/bin/env bash
# Build named ICC targets in a separate, non-sanitized Debug tree.
set -euo pipefail

if (( $# < 3 )); then
  printf 'Usage: %s /absolute/source/dir /absolute/build/dir TARGET [TARGET ...]\n' "$0" >&2
  exit 2
fi

source_dir=$1
build_dir=$2
shift 2

if [[ "$source_dir" != /* || "$build_dir" != /* ||
      ! -f "$source_dir/Build/Cmake/CMakeLists.txt" ]]; then
  printf 'Source and build directories must be absolute; source must be an iccDEV checkout.\n' >&2
  exit 2
fi

cmake -S "$source_dir/Build/Cmake" -B "$build_dir" -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug -DENABLE_TOOLS=ON \
  -DENABLE_WXWIDGETS=OFF -DENABLE_SANITIZERS=OFF \
  -DENABLE_COVERAGE=OFF -DENABLE_STATIC_LIBS=OFF \
  -DENABLE_SHARED_LIBS=ON
cmake --build "$build_dir" --parallel 4 --target "$@"
