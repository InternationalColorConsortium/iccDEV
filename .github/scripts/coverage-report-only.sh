#!/usr/bin/env bash
# Copyright (c) International Color Consortium.
# SPDX-License-Identifier: BSD-3-Clause
# See LICENSE.md for the complete license text.
#
# Source after `set -euo pipefail` in ci-code-coverage steps. The workflow
# measures and reports coverage; it does not test. A failed check or tool run
# becomes a warning annotation and the step continues. Use coverage_fatal only
# where coverage cannot be measured (build, install, missing coverage data) or
# where an input must not be used (pinned download hashes).

set +e -E

# Annotations bypass redirections and command substitutions in the step.
exec {coverage_fd}>&2
# Count in a file so warnings raised in subshells are included.
coverage_warnings=$(mktemp)
coverage_fatal_status=0

coverage_warn() {
    local message=${1//'%'/'%25'}
    message=${message//$'\r'/'%0D'}
    message=${message//$'\n'/'%0A'}
    printf '.\n' >> "$coverage_warnings"
    printf '::warning title=ci-code-coverage report-only::%s\n' "$message" >&"$coverage_fd"
}

coverage_fatal() {
    printf '::error title=ci-code-coverage::%s\n' "$1" >&"$coverage_fd"
    coverage_fatal_status=1
    exit 1
}

coverage_on_error() {
    local status=$1 line=$2 command=$3
    if ((status >= 128)); then
        coverage_warn "line $line: signal exit $status: $command"
    else
        coverage_warn "line $line: exit $status: $command"
    fi
}

coverage_on_exit() {
    local status=$?
    trap - ERR
    if ((coverage_fatal_status)); then
        exit "$status"
    fi
    if ((status)); then
        coverage_warn "step ended with status $status"
    fi
    local count
    count=$(wc -l < "$coverage_warnings")
    rm -f "$coverage_warnings"
    if ((count)); then
        printf '[WARN] %d report-only check(s) did not match.\n' "$count" >&"$coverage_fd"
    else
        printf '[OK] All report-only checks matched.\n' >&"$coverage_fd"
    fi
    exit 0
}

trap 'coverage_on_error "$?" "$LINENO" "$BASH_COMMAND"' ERR
trap coverage_on_exit EXIT
