#!/usr/bin/env bash
# Forward the maintainer's literal Valgrind options, ICC binary, and arguments.
set -euo pipefail

if (( $# == 0 )); then
  printf 'Usage: %s --tool=memcheck --error-exitcode=86 /absolute/icc/binary [arguments ...]\n' "$0" >&2
  exit 2
fi

exec valgrind "$@"
