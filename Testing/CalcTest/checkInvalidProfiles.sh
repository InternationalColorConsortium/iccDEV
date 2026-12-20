#!/bin/sh
# The 77 tracked calculator profiles must fail validation with the CLI's
# critical-error exit status. Keep every tool output and status on the terminal.
set -eu

script_dir=$(CDPATH= cd "$(dirname "$0")" && pwd)
cd "$script_dir"
command -v iccDumpProfile

count=0
for profile in calcOverMem_*.icc calcUnderStack_*.icc; do
  if [ ! -f "$profile" ]; then
    printf 'Missing invalid-profile fixture: %s\n' "$profile" >&2
    exit 1
  fi
  printf '\n=== iccDumpProfile -v %s ===\n' "$profile"
  result=0
  iccDumpProfile -v "$profile" || result=$?
  printf 'iccDumpProfile exit status: %s\n' "$result"
  if [ "$result" -ne 255 ]; then
    printf 'Expected critical-error exit 255 for %s; got %s\n' \
      "$profile" "$result" >&2
    exit 1
  fi
  count=$((count + 1))
done
if [ "$count" -ne 77 ]; then
  printf 'Expected 77 invalid profiles; found %s\n' "$count" >&2
  exit 1
fi
printf 'Invalid profiles rejected: %s\n' "$count"
