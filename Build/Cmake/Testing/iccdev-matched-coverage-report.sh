#!/bin/bash
###############################################################################
# Copyright (c) 2026 International Color Consortium.
#                 All rights reserved.
#                 https://color.org
#
# This source file is licensed under the BSD 3-Clause "New" or "Revised"
# License used by ICC software projects.
#
# Generate llvm-cov reports with profraw data matched to the owning object.
###############################################################################

set -euo pipefail

if [ "$#" -ne 3 ]; then
  echo "usage: $0 BUILD_DIR PROFRAW_DIR REPORT_DIR" >&2
  exit 2
fi

BUILD_DIR="$1"
PROFRAW_DIR="$2"
REPORT_DIR="$3"

LLVM_COV="${LLVM_COV:-llvm-cov-18}"
LLVM_PROFDATA="${LLVM_PROFDATA:-llvm-profdata-18}"
IGNORE_REGEX="${IGNORE_FILENAME_REGEX:-(^|/)(third_party|test|tests)(/|$)|^/usr/}"
FIND="${FIND:-$(command -v gfind || command -v find)}"
SORT="${SORT:-$(command -v gsort || command -v sort)}"

if ! "$FIND" "$BUILD_DIR" -maxdepth 0 -printf '' >/dev/null 2>&1; then
  echo "GNU find is required; install findutils or set FIND to gfind" >&2
  exit 1
fi

if ! printf '' | "$SORT" -z >/dev/null; then
  echo "GNU sort is required; install coreutils or set SORT to gsort" >&2
  exit 1
fi

if [ -z "$REPORT_DIR" ] || [ -L "$REPORT_DIR" ]; then
  echo "unsafe report directory: $REPORT_DIR" >&2
  exit 1
fi
mkdir -p "$REPORT_DIR"
report_abs="$(cd "$REPORT_DIR" && pwd -P)"
build_abs="$(cd "$BUILD_DIR" && pwd -P)"
profraw_abs="$(cd "$PROFRAW_DIR" && pwd -P)"
case "$report_abs" in
  /|"${HOME:-}"|"$(pwd -P)"|"$build_abs"|"$profraw_abs")
    echo "refusing to use unsafe report directory: $report_abs" >&2
    exit 1
    ;;
esac

marker="$REPORT_DIR/.iccdev-matched-coverage-report"
if [ -L "$marker" ] || { [ -e "$marker" ] &&
  ! grep -qx 'iccdev-matched-coverage-report v1' "$marker"; }; then
  echo "report directory has an invalid ownership marker: $REPORT_DIR" >&2
  exit 1
fi

# Reports from older helper versions have no marker. Recognize a completed
# legacy report by its own mapping and metadata before replacing its outputs.
legacy_report=false
if [ ! -e "$marker" ] &&
   [ -f "$REPORT_DIR/matched-objects.tsv" ] &&
   [ -f "$REPORT_DIR/coverage-summary.txt" ] &&
   [ -f "$REPORT_DIR/coverage-env.txt" ]; then
  map_header=""
  IFS= read -r map_header < "$REPORT_DIR/matched-objects.tsv" || true
  if [ "$map_header" = $'signature\tobject\tprofraw_files\tcovered_score' ] &&
     grep -Eq '^matched_object_count=[1-9][0-9]*$' "$REPORT_DIR/coverage-env.txt" &&
     grep -Eq '^profile_signature_count=[1-9][0-9]*$' "$REPORT_DIR/coverage-env.txt"; then
    legacy_report=true
  fi
fi

# Only these subdirectories belong to this helper. A marker or a completed
# legacy report protects unrelated caller data from removal.
owned_dirs=(html lcov matched profdata probes)
for subdir in "${owned_dirs[@]}"; do
  path="$REPORT_DIR/$subdir"
  if [ -L "$path" ] || { [ -e "$path" ] && [ ! -d "$path" ]; }; then
    echo "report output is not a directory: $path" >&2
    exit 1
  fi
  if [ -d "$path" ] && [ ! -e "$marker" ] &&
     [ "$legacy_report" != true ] &&
     [ -n "$("$FIND" "$path" -mindepth 1 -print -quit)" ]; then
    echo "refusing to clear unmarked report output: $path" >&2
    exit 1
  fi
done

printf 'iccdev-matched-coverage-report v1\n' > "$marker"
for subdir in "${owned_dirs[@]}"; do
  path="$REPORT_DIR/$subdir"
  mkdir -p "$path"
  "$FIND" "$path" -mindepth 1 -depth -delete
done
rmdir "$REPORT_DIR/probes"

candidates_file="$REPORT_DIR/candidate-objects.txt"
signatures_file="$REPORT_DIR/profile-signatures.txt"
mapping_file="$REPORT_DIR/matched-objects.tsv"
probe_file="$REPORT_DIR/probe-candidates.tsv"
probe_failure_file="$REPORT_DIR/probe-command-failures.txt"
summary_file="$REPORT_DIR/coverage-summary.txt"
env_file="$REPORT_DIR/coverage-env.txt"
lcov_file="$REPORT_DIR/lcov.info"
probe_tmp_dir="$(mktemp -d "$REPORT_DIR/.probe-tmp.XXXXXX")"

cleanup()
{
  rm -rf -- "$probe_tmp_dir"
}
trap cleanup EXIT

: > "$candidates_file"
: > "$mapping_file"
: > "$probe_file"
: > "$probe_failure_file"
: > "$summary_file"
: > "$env_file"
: > "$lcov_file"

printf 'signature\tobject\tresult\tllvm_cov_exit\tmismatch_functions\tcovered_score\tselected\n' \
  > "$probe_file"
{
  printf 'llvm-cov command failures from candidate probing.\n'
  printf 'Expected mismatched-data rejections are recorded in probe-candidates.tsv.\n'
} > "$probe_failure_file"

"$FIND" "$BUILD_DIR" -path '*/Tools/*' -type f -executable \
  ! -name iccDumpProfileGui -print >> "$candidates_file"
"$FIND" "$BUILD_DIR" -name 'lib*.so' \( -type f -o -type l \) \
  -print >> "$candidates_file"
"$SORT" -u -o "$candidates_file" "$candidates_file"

"$FIND" "$PROFRAW_DIR" -name '*.profraw' -printf '%f\n' \
  | sed -nE 's/.*-([0-9]+)(_[0-9]+)?\.profraw$/\1/p' \
  | "$SORT" -u > "$signatures_file"

if [ ! -s "$candidates_file" ]; then
  echo "no coverage objects found under $BUILD_DIR" >&2
  exit 1
fi

if [ ! -s "$signatures_file" ]; then
  echo "no profraw binary signatures found under $PROFRAW_DIR" >&2
  exit 1
fi

safe_name()
{
  basename "$1" | tr -c 'A-Za-z0-9_.-' '_'
}

total_score()
{
  awk '
    $1 == "TOTAL" {
      regions = $2 - $3
      funcs = $5 - $6
      lines = $8 - $9
      branches = $11 - $12
      print regions + funcs + lines + branches
      found = 1
      exit
    }
    END {
      if (!found) {
        print 0
      }
    }
  ' "$1"
}

total_fields()
{
  awk '
    $1 == "TOTAL" {
      print $2, $3, $5, $6, $8, $9, $11, $12
      found = 1
      exit
    }
    END {
      if (!found) {
        print "0 0 0 0 0 0 0 0"
      }
    }
  ' "$1"
}

percent_covered()
{
  local total="$1"
  local missed="$2"

  awk -v total="$total" -v missed="$missed" '
    BEGIN {
      if (total == 0) {
        print "-"
      } else {
        printf "%.2f%%", ((total - missed) * 100.0) / total
      }
    }
  '
}

sum_regions=0
sum_missed_regions=0
sum_functions=0
sum_missed_functions=0
sum_lines=0
sum_missed_lines=0
sum_branches=0
sum_missed_branches=0
matched_count=0
unmatched_count=0
max_html_mismatch=0
html_failure_count=0
lcov_failure_count=0
probe_candidate_count=0
probe_mismatch_count=0
probe_mismatched_function_count=0
probe_command_failure_count=0
probe_zero_coverage_count=0
probe_compatible_count=0

printf 'signature\tobject\tprofraw_files\tcovered_score\n' > "$mapping_file"

while IFS= read -r signature; do
  profdata="$REPORT_DIR/profdata/${signature}.profdata"
  profraw_inputs="$REPORT_DIR/profdata/${signature}.inputs.txt"
  mapfile -d '' -t profraw_files < <(
    "$FIND" "$PROFRAW_DIR" \
      \( -name "*-${signature}.profraw" -o -name "*-${signature}_[0-9]*.profraw" \) \
      -print0 | "$SORT" -z
  )
  if [ "${#profraw_files[@]}" -eq 0 ]; then
    unmatched_count=$((unmatched_count + 1))
    continue
  fi

  printf '%s\n' "${profraw_files[@]}" > "$profraw_inputs"
  "$LLVM_PROFDATA" merge \
    -sparse \
    --failure-mode=any \
    --num-threads=1 \
    --input-files="$profraw_inputs" \
    -o "$profdata"

  best_object=""
  best_report=""
  best_error=""
  best_score=0
  signature_probe_rows="$probe_tmp_dir/${signature}.tsv"
  : > "$signature_probe_rows"

  while IFS= read -r object; do
    probe_report="$probe_tmp_dir/probe-report.txt"
    probe_error="$probe_tmp_dir/probe-error.txt"
    probe_candidate_count=$((probe_candidate_count + 1))

    set +e
    "$LLVM_COV" report "$object" \
      -instr-profile="$profdata" \
      -ignore-filename-regex="$IGNORE_REGEX" \
      > "$probe_report" 2> "$probe_error"
    cov_rc="$?"
    set -e

    mismatch_functions="$(
      sed -nE \
        's/.*warning: ([0-9]+) functions have mismatched data.*/\1/p' \
        "$probe_error" \
        | awk '{sum += $1} END {print sum + 0}'
    )"
    if [ "$mismatch_functions" -ne 0 ]; then
      probe_mismatch_count=$((probe_mismatch_count + 1))
      probe_mismatched_function_count=$((
        probe_mismatched_function_count + mismatch_functions
      ))
    fi

    if [ "$cov_rc" -ne 0 ]; then
      probe_command_failure_count=$((probe_command_failure_count + 1))
      printf '%s\t%s\tllvm-cov-error\t%s\t%s\t-\n' \
        "$signature" "$object" "$cov_rc" "$mismatch_functions" \
        >> "$signature_probe_rows"
      {
        printf '\nsignature=%s object=%s exit=%s\n' \
          "$signature" "$object" "$cov_rc"
        cat "$probe_error"
      } >> "$probe_failure_file"
      continue
    fi
    if [ "$mismatch_functions" -ne 0 ]; then
      printf '%s\t%s\tmismatched-data\t0\t%s\t-\n' \
        "$signature" "$object" "$mismatch_functions" \
        >> "$signature_probe_rows"
      continue
    fi

    score="$(total_score "$probe_report")"
    if [ "$score" -eq 0 ]; then
      probe_zero_coverage_count=$((probe_zero_coverage_count + 1))
      printf '%s\t%s\tzero-coverage\t0\t0\t0\n' \
        "$signature" "$object" >> "$signature_probe_rows"
      continue
    fi

    probe_compatible_count=$((probe_compatible_count + 1))
    printf '%s\t%s\tcompatible\t0\t0\t%s\n' \
      "$signature" "$object" "$score" >> "$signature_probe_rows"
    if [ "$score" -gt "$best_score" ]; then
      best_score="$score"
      best_object="$object"
      best_report="$probe_tmp_dir/${signature}-best-report.txt"
      best_error="$probe_tmp_dir/${signature}-best-error.txt"
      cp "$probe_report" "$best_report"
      cp "$probe_error" "$best_error"
    fi
  done < "$candidates_file"

  awk -F '\t' -v OFS='\t' -v selected="$best_object" '
    {
      if (selected != "" && $2 == selected) {
        print $0, "yes"
      } else {
        print $0, "no"
      }
    }
  ' "$signature_probe_rows" >> "$probe_file"

  if [ -z "$best_object" ] || [ "$best_score" -eq 0 ]; then
    echo "no aligned coverage object found for signature $signature" >&2
    unmatched_count=$((unmatched_count + 1))
    continue
  fi

  matched_count=$((matched_count + 1))
  object_safe="$(safe_name "$best_object")"
  matched_report="$REPORT_DIR/matched/${matched_count}-${object_safe}.txt"
  matched_error="$REPORT_DIR/matched/${matched_count}-${object_safe}.err"
  cp "$best_report" "$matched_report"
  cp "$best_error" "$matched_error"

  read -r regions missed_regions funcs missed_funcs lines missed_lines \
    branches missed_branches < <(total_fields "$matched_report")
  sum_regions=$((sum_regions + regions))
  sum_missed_regions=$((sum_missed_regions + missed_regions))
  sum_functions=$((sum_functions + funcs))
  sum_missed_functions=$((sum_missed_functions + missed_funcs))
  sum_lines=$((sum_lines + lines))
  sum_missed_lines=$((sum_missed_lines + missed_lines))
  sum_branches=$((sum_branches + branches))
  sum_missed_branches=$((sum_missed_branches + missed_branches))

  printf '%s\t%s\t%s\t%s\n' \
    "$signature" "$best_object" "${#profraw_files[@]}" "$best_score" \
    >> "$mapping_file"

  html_dir="$REPORT_DIR/html/${matched_count}-${object_safe}"
  set +e
  "$LLVM_COV" show "$best_object" \
    -instr-profile="$profdata" \
    -format=html \
    -output-dir="$html_dir" \
    -show-line-counts-or-regions \
    -show-expansions \
    -show-branches=count \
    -ignore-filename-regex="$IGNORE_REGEX" \
    > "$REPORT_DIR/matched/${matched_count}-${object_safe}-html.out" \
    2> "$REPORT_DIR/matched/${matched_count}-${object_safe}-html.err"
  html_rc="$?"
  set -e
  if [ "$html_rc" -ne 0 ]; then
    echo "llvm-cov show failed for $best_object (exit $html_rc)" >&2
    html_failure_count=$((html_failure_count + 1))
  fi
  html_mismatch="$(
    grep -oE '[0-9]+ functions have mismatched data' \
      "$REPORT_DIR/matched/${matched_count}-${object_safe}-html.err" \
      | awk '{print $1}' \
      | head -1 || true
  )"
  if [ "${html_mismatch:-0}" -gt "$max_html_mismatch" ]; then
    max_html_mismatch="$html_mismatch"
  fi

  lcov_part="$REPORT_DIR/lcov/${matched_count}-${object_safe}.info"
  set +e
  "$LLVM_COV" export "$best_object" \
    -instr-profile="$profdata" \
    -format=lcov \
    -ignore-filename-regex="$IGNORE_REGEX" \
    > "$lcov_part" \
    2> "$REPORT_DIR/lcov/${matched_count}-${object_safe}.err"
  lcov_rc="$?"
  set -e
  if [ "$lcov_rc" -ne 0 ]; then
    : > "$lcov_part"
    echo "llvm-cov export failed for $best_object (exit $lcov_rc)" >&2
    lcov_failure_count=$((lcov_failure_count + 1))
  fi
  cat "$lcov_part" >> "$lcov_file"
done < "$signatures_file"

if [ "$unmatched_count" -ne 0 ]; then
  echo "$unmatched_count profraw signature(s) could not be matched" >&2
  exit 1
fi

if [ "$max_html_mismatch" -ne 0 ]; then
  echo "matched reports still produced llvm-cov mismatch diagnostics" >&2
  exit 1
fi

if [ "$html_failure_count" -ne 0 ] || [ "$lcov_failure_count" -ne 0 ]; then
  printf '%s HTML report(s) and %s LCOV export(s) failed\n' \
    "$html_failure_count" "$lcov_failure_count" >&2
  exit 1
fi

region_pct="$(percent_covered "$sum_regions" "$sum_missed_regions")"
func_pct="$(percent_covered "$sum_functions" "$sum_missed_functions")"
line_pct="$(percent_covered "$sum_lines" "$sum_missed_lines")"
branch_pct="$(percent_covered "$sum_branches" "$sum_missed_branches")"

{
  printf '%-60s %10s %10s %9s %10s %10s %9s %10s %10s %9s %10s %10s %9s\n' \
    Filename Regions Missed Cover Functions Missed Cover Lines Missed Cover \
    Branches Missed Cover
  printf '%-60s %10s %10s %9s %10s %10s %9s %10s %10s %9s %10s %10s %9s\n' \
    TOTAL "$sum_regions" "$sum_missed_regions" "$region_pct" \
    "$sum_functions" "$sum_missed_functions" "$func_pct" \
    "$sum_lines" "$sum_missed_lines" "$line_pct" \
    "$sum_branches" "$sum_missed_branches" "$branch_pct"
  printf '\nMatched coverage objects\n'
  printf '========================\n\n'
  cat "$mapping_file"
  printf '\nCandidate probe classification\n'
  printf '==============================\n\n'
  printf 'Each signature is tested against every candidate object.\n'
  printf 'Mismatched-data rows are rejected candidates, not accepted coverage.\n'
  printf 'Candidate object probes: %s\n' "$probe_candidate_count"
  printf 'Candidates with mismatch diagnostics: %s\n' "$probe_mismatch_count"
  printf 'Mismatched function records in rejected probes: %s\n' \
    "$probe_mismatched_function_count"
  printf 'llvm-cov command failures: %s\n' "$probe_command_failure_count"
  printf 'Zero-coverage candidates: %s\n' "$probe_zero_coverage_count"
  printf 'Compatible candidates: %s\n' "$probe_compatible_count"
  printf 'Selected coverage mismatches: 0\n'
  printf 'Detailed classification: probe-candidates.tsv\n'
  printf '\nPer-object llvm-cov reports\n'
  printf '===========================\n'
  for report in "$REPORT_DIR"/matched/*.txt; do
    [ -f "$report" ] || continue
    printf '\n## %s\n\n' "$(basename "$report")"
    cat "$report"
  done
} > "$summary_file"

html_count="$(find "$REPORT_DIR/html" -name '*.html' 2>/dev/null | wc -l)"
lcov_records="$(grep -c '^SF:' "$lcov_file" 2>/dev/null || true)"
lcov_records="${lcov_records:-0}"
profdata_kb="$(
  find "$REPORT_DIR/profdata" -name '*.profdata' -printf '%s\n' \
    | awk '{sum += $1} END {printf "%d", sum / 1024}'
)"

if [ "$html_count" -eq 0 ]; then
  echo "matched coverage report produced no HTML pages" >&2
  exit 1
fi

if [ "$lcov_records" -eq 0 ]; then
  echo "matched coverage report produced no LCOV source records" >&2
  exit 1
fi

{
  printf 'mismatch_count=0\n'
  printf 'html_mismatch_count=0\n'
  printf 'probe_candidate_count=%s\n' "$probe_candidate_count"
  printf 'probe_mismatch_count=%s\n' "$probe_mismatch_count"
  printf 'probe_mismatched_function_count=%s\n' \
    "$probe_mismatched_function_count"
  printf 'probe_command_failure_count=%s\n' "$probe_command_failure_count"
  printf 'probe_zero_coverage_count=%s\n' "$probe_zero_coverage_count"
  printf 'probe_compatible_count=%s\n' "$probe_compatible_count"
  printf 'matched_object_count=%s\n' "$matched_count"
  printf 'profile_signature_count=%s\n' "$(wc -l < "$signatures_file")"
  printf 'html_count=%s\n' "$html_count"
  printf 'lcov_records=%s\n' "$lcov_records"
  printf 'profdata_kb=%s\n' "$profdata_kb"
  printf 'region_pct=%s\n' "$region_pct"
  printf 'func_pct=%s\n' "$func_pct"
  printf 'line_pct=%s\n' "$line_pct"
  printf 'branch_pct=%s\n' "$branch_pct"
} > "$env_file"

printf 'Matched %s profraw signature(s) to coverage objects without mismatches\n' \
  "$matched_count"
