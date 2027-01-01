#!/usr/bin/env python3
###############################################################
# Copyright (c) 2026 International Color Consortium.
# All rights reserved.
# https://color.org
#
# Intent: Verify trusted CI-completion label refresh and PR-head status proof.
###############################################################

import json
import os
from pathlib import Path
import subprocess
import tempfile

import yaml


ROOT = Path(__file__).resolve().parents[2]
WORKFLOW = ROOT / ".github/workflows/update-labels.yml"


def labeler_step():
    workflow = yaml.safe_load(WORKFLOW.read_text(encoding="ascii"))
    return next(
        step for step in workflow["jobs"]["label-status"]["steps"]
        if step.get("name") == "Evaluate and label PRs"
    )


def pr_list_step():
    workflow = yaml.safe_load(WORKFLOW.read_text(encoding="ascii"))
    return next(
        step for step in workflow["jobs"]["label-status"]["steps"]
        if step.get("name") == "Build PR list"
    )


def test_completion_refresh_uses_trusted_metadata_only():
    workflow = yaml.safe_load(WORKFLOW.read_text(encoding="ascii"))
    triggers = workflow.get("on", workflow.get(True))
    assert triggers["workflow_run"]["types"] == ["completed"]
    assert "edited" in triggers["pull_request_target"]["types"]
    assert "closed" in triggers["pull_request_target"]["types"]
    assert "labeled" not in triggers["pull_request_target"]["types"]
    assert set(triggers["workflow_run"]["workflows"]) == {
        "ci-pr-action", "ci-codeql-security"
    }
    job = workflow["jobs"]["label-status"]
    assert "workflow_run.head_repository.full_name == github.repository" in job["if"]
    assert "github.event.label" not in job["if"]
    assert job["permissions"]["actions"] == "read"
    assert "github.ref == 'refs/heads/master'" in job["if"]
    assert all("pull_request.head" not in str(step.get("with", ""))
               for step in job["steps"])


MOCK_GH = r'''
gh() {
  case "$1:$2" in
    pr:view)
      if [[ "$*" == *"--json headRefOid,baseRefName"* ]]; then
        printf '%s\n' "$LATEST_PR_DATA"
      else
        printf '%s\n' "$PR_DATA"
      fi
      ;;
    pr:edit)
      printf '%s\n' "$*" >> "$WRITE_LOG"
      ;;
    api:repos/example/repo/commits/head/status)
      status_query_count=0
      if [[ -f "$STATUS_QUERY_COUNT_FILE" ]]; then
        status_query_count=$(cat "$STATUS_QUERY_COUNT_FILE")
      fi
      status_query_count=$(( status_query_count + 1 ))
      printf '%s\n' "$status_query_count" > "$STATUS_QUERY_COUNT_FILE"
      if (( status_query_count > 1 )) && [[ "${STATUS_QUERY_FAIL_AFTER:-0}" == 1 ]]; then
        return 1
      fi
      if (( status_query_count > 1 )) && [[ -n "${STATUS_LINE_AFTER:-}" ]]; then
        printf '%s\n' "$STATUS_LINE_AFTER"
      else
        printf '%s\n' "$STATUS_LINE"
      fi
      ;;
    api:repos/example/repo/actions/runs/42)
      printf '%s\n' "$RUN_LINE"
      ;;
    api:--paginate)
      printf '%s\n' "$CHECK_PAGES"
      ;;
    *)
      printf 'Unexpected gh call: %s\n' "$*" >&2
      return 2
      ;;
  esac
}
'''


MOCK_PR_LIST_GH = r'''
gh() {
  case "$1:$2" in
    api:repos/example/repo/pulls/7)
      printf '%s\n' "$PR_DATA"
      ;;
    api:--paginate)
      [[ "$3" == 'repos/example/repo/pulls?state=open&per_page=100' ]] || return 2
      printf '7\n8\n'
      ;;
    *)
      printf 'Unexpected gh call: %s\n' "$*" >&2
      return 2
      ;;
  esac
}
'''


HEAD_SHA = "a" * 40


def run_pr_list(*, event="workflow_dispatch", pr_number="7",
                expected_head_sha=HEAD_SHA, state="open", base="master",
                repo="example/repo", actual_head=HEAD_SHA):
    with tempfile.TemporaryDirectory() as temp:
        scratch = Path(temp)
        env = dict(
            os.environ, BASH_ENV="/dev/null", GIT_CONFIG_GLOBAL=str(scratch / "gitconfig"),
            GH_REPO="example/repo", GH_EVENT_NAME=event, EVENT_PR_NUMBER="",
            DISPATCH_PR_NUMBER=pr_number, EXPECTED_HEAD_SHA=expected_head_sha,
            GITHUB_OUTPUT=str(scratch / "output"),
            PR_DATA=json.dumps({
                "state": state, "base": {"ref": base},
                "head": {"sha": actual_head, "repo": {"full_name": repo}},
            }),
        )
        result = subprocess.run(
            ["bash", "--noprofile", "--norc", "-c", MOCK_PR_LIST_GH + pr_list_step()["run"]],
            cwd=scratch, env=env, capture_output=True, text=True,
        )
        output = scratch / "output"
        return result, output.read_text().splitlines() if output.exists() else []


def test_focused_manual_refresh_requires_exact_open_same_repo_master_head():
    result, output = run_pr_list()
    assert result.returncode == 0, result.stdout + result.stderr
    assert output == ["prs=7", "mode=single", f"expected_head_sha={HEAD_SHA}"]

    invalid = (
        {"pr_number": ""}, {"pr_number": "7 8"},
        {"expected_head_sha": ""}, {"expected_head_sha": "bad"},
        {"state": "closed"}, {"base": "develop"},
        {"repo": "other/repo"}, {"actual_head": "b" * 40},
    )
    for options in invalid:
        result, output = run_pr_list(**options)
        assert result.returncode != 0, (options, result.stdout, result.stderr)
        assert output == [], options


def test_manual_refresh_without_inputs_scans_open_prs():
    result, output = run_pr_list(pr_number="", expected_head_sha="")
    assert result.returncode == 0, result.stdout + result.stderr
    assert output == ["prs=7 8", "mode=batch"]


def run_labeler(*, status_line, later_status_line="", fail_later_status=False,
                run_line="ci-pr-action|completed|success|workflow_dispatch|master|.github/workflows/ci-pr-action.yml|2026-11-08T17:03:11Z|2026-11-08T17:04:00Z|PR #1 @ head",
                checks=None, labels=None, draft=False, merge_state="CLEAN",
                latest_head="head", base="master", latest_base=None,
                expected_head_sha="", state="OPEN"):
    if checks is None:
        checks = [{"name": "Rebase Safety", "status": "completed",
                   "conclusion": "success"}]
    if labels is None:
        labels = ["pending"]
    # Existing cases vary a single field in the run metadata; supply the
    # matching PR/head title unless a case explicitly tests that field.
    if run_line.count("|") == 7:
        run_line += "|PR #1 @ head"
    with tempfile.TemporaryDirectory() as temp:
        scratch = Path(temp)
        env = dict(
            os.environ, BASH_ENV="/dev/null", GIT_CONFIG_GLOBAL=str(scratch / "gitconfig"),
            GH_REPO="example/repo", PR_LIST="1", GITHUB_OUTPUT=str(scratch / "output"),
            EXPECTED_HEAD_SHA=expected_head_sha,
            GITHUB_WORKSPACE=temp, WRITE_LOG=str(scratch / "writes"),
            STATUS_LINE=status_line, STATUS_LINE_AFTER=later_status_line,
            STATUS_QUERY_FAIL_AFTER="1" if fail_later_status else "0",
            STATUS_QUERY_COUNT_FILE=str(scratch / "status-query-count"),
            RUN_LINE=run_line,
            LATEST_PR_DATA=json.dumps({
                "headRefOid": latest_head, "state": "OPEN",
                "isDraft": draft, "mergeStateStatus": merge_state,
                "baseRefName": base if latest_base is None else latest_base,
            }),
            CHECK_PAGES=json.dumps([{"check_runs": checks}]),
            PR_DATA=json.dumps({
                "isCrossRepository": False, "headRefOid": "head", "baseRefName": base,
                "isDraft": draft, "mergeStateStatus": merge_state, "state": state,
                "labels": [{"name": label} for label in labels],
            }),
        )
        result = subprocess.run(
            ["bash", "--noprofile", "--norc", "-c", MOCK_GH + labeler_step()["run"]],
            cwd=scratch, env=env, capture_output=True, text=True,
        )
        writes = scratch / "writes"
        return result, writes.read_text().splitlines() if writes.exists() else []


TRUSTED_STATUS = (
    "success|1|success||https://github.com/example/repo/actions/runs/42|"
    "Manual validation: success|2026-11-08T17:03:57Z|101"
)


def test_trusted_master_ref_dispatch_can_mark_current_head_merge_ready():
    result, writes = run_labeler(status_line=TRUSTED_STATUS)
    assert result.returncode == 0, result.stdout + result.stderr
    assert len(writes) == 1
    assert "--add-label passed,Merge Ready" in writes[0]
    assert "--remove-label failed,pending" in writes[0]


def test_status_provenance_and_current_checks_fail_closed():
    cases = (
        ("wrong-creator", TRUSTED_STATUS.replace("success||https", "success|attacker|https"),
         "ci-pr-action|completed|success|workflow_dispatch|master|.github/workflows/ci-pr-action.yml|2026-11-08T17:03:11Z|2026-11-08T17:04:00Z", None, "pending"),
        ("wrong-repository", TRUSTED_STATUS.replace("example/repo", "other/repo"),
         "ci-pr-action|completed|success|workflow_dispatch|master|.github/workflows/ci-pr-action.yml|2026-11-08T17:03:11Z|2026-11-08T17:04:00Z", None, "pending"),
        ("wrong-run", TRUSTED_STATUS,
         "ci-codeql-security|completed|success|workflow_dispatch|master|.github/workflows/ci-pr-action.yml|2026-11-08T17:03:11Z|2026-11-08T17:04:00Z", None, "pending"),
        ("unfinished-run", TRUSTED_STATUS,
         "ci-pr-action|in_progress||workflow_dispatch|master|.github/workflows/ci-pr-action.yml|2026-11-08T17:03:11Z|2026-11-08T17:04:00Z", None, "pending"),
        ("untrusted-ref", TRUSTED_STATUS,
         "ci-pr-action|completed|success|workflow_dispatch|feature|.github/workflows/ci-pr-action.yml|2026-11-08T17:03:11Z|2026-11-08T17:04:00Z", None, "pending"),
        ("wrong-workflow-path", TRUSTED_STATUS,
         "ci-pr-action|completed|success|workflow_dispatch|master|.github/workflows/other.yml|2026-11-08T17:03:11Z|2026-11-08T17:04:00Z", None, "pending"),
        ("not-dispatch", TRUSTED_STATUS,
         "ci-pr-action|completed|success|pull_request|master|.github/workflows/ci-pr-action.yml|2026-11-08T17:03:11Z|2026-11-08T17:04:00Z", None, "pending"),
        ("wrong-pr-title", TRUSTED_STATUS,
         "ci-pr-action|completed|success|workflow_dispatch|master|.github/workflows/ci-pr-action.yml|2026-11-08T17:03:11Z|2026-11-08T17:04:00Z|PR #2 @ head", None, "pending"),
        ("wrong-head-title", TRUSTED_STATUS,
         "ci-pr-action|completed|success|workflow_dispatch|master|.github/workflows/ci-pr-action.yml|2026-11-08T17:03:11Z|2026-11-08T17:04:00Z|PR #1 @ older-head", None, "pending"),
        ("missing-title", TRUSTED_STATUS,
         "ci-pr-action|completed|success|workflow_dispatch|master|.github/workflows/ci-pr-action.yml|2026-11-08T17:03:11Z|2026-11-08T17:04:00Z|", None, "pending"),
        ("after-completion", TRUSTED_STATUS.replace("17:03:57Z", "17:05:00Z"),
         "ci-pr-action|completed|success|workflow_dispatch|master|.github/workflows/ci-pr-action.yml|2026-11-08T17:03:11Z|2026-11-08T17:04:00Z", None, "pending"),
        ("wrong-description", TRUSTED_STATUS.replace("Manual validation", "Forged validation"),
         "ci-pr-action|completed|success|workflow_dispatch|master|.github/workflows/ci-pr-action.yml|2026-11-08T17:03:11Z|2026-11-08T17:04:00Z", None, "pending"),
        ("pending-status", TRUSTED_STATUS.replace("success|1", "pending|1"),
         "ci-pr-action|completed|success|workflow_dispatch|master|.github/workflows/ci-pr-action.yml|2026-11-08T17:03:11Z|2026-11-08T17:04:00Z", None, "pending"),
        ("failed-check", TRUSTED_STATUS,
         "ci-pr-action|completed|success|workflow_dispatch|master|.github/workflows/ci-pr-action.yml|2026-11-08T17:03:11Z|2026-11-08T17:04:00Z",
         [{"name": "Rebase Safety", "status": "completed", "conclusion": "failure"}],
         "failed"),
        ("pending-check", TRUSTED_STATUS,
         "ci-pr-action|completed|success|workflow_dispatch|master|.github/workflows/ci-pr-action.yml|2026-11-08T17:03:11Z|2026-11-08T17:04:00Z",
         [{"name": "Rebase Safety", "status": "in_progress", "conclusion": None}],
         "pending"),
    )
    for name, status_line, run_line, checks, expected in cases:
        result, writes = run_labeler(status_line=status_line, run_line=run_line,
                                     checks=checks)
        assert result.returncode == 0, (name, result.stdout, result.stderr)
        if expected == "pending":
            assert writes == [], (name, writes)  # Already pending; no API write.
        else:
            assert len(writes) == 1, (name, writes)
            assert f"--add-label {expected}" in writes[0], (name, writes)
            assert "Merge Ready" not in writes[0].split("--add-label", 1)[1].split("--remove-label", 1)[0]


def test_merge_ready_requires_clean_nondraft_current_head():
    for options in ({"draft": True}, {"merge_state": "DIRTY"}):
        result, writes = run_labeler(status_line=TRUSTED_STATUS, **options)
        assert result.returncode == 0, result.stdout + result.stderr
        assert len(writes) == 1
        assert "--add-label passed" in writes[0]
        assert "--add-label passed,Merge Ready" not in writes[0]

    result, writes = run_labeler(status_line=TRUSTED_STATUS, latest_head="new-head")
    assert result.returncode == 0, result.stdout + result.stderr
    assert writes == []


def test_focused_refresh_does_not_update_a_head_changed_after_pr_selection():
    result, writes = run_labeler(
        status_line=TRUSTED_STATUS, expected_head_sha=HEAD_SHA,
        labels=["passed", "Merge Ready"],
    )
    assert result.returncode == 0, result.stdout + result.stderr
    assert writes == []


def test_new_pending_status_clears_stale_ready_for_skip_and_ordinary_ci_labels():
    pending_status = "pending|1|pending|||||102"
    for control_label in ("ci:skip", "ci:full"):
        result, writes = run_labeler(
            status_line=pending_status,
            labels=["passed", "Merge Ready", control_label],
        )
        assert result.returncode == 0, (control_label, result.stdout, result.stderr)
        assert len(writes) == 1, (control_label, writes)
        assert "--add-label pending" in writes[0]
        assert "--remove-label passed,failed,Merge Ready" in writes[0]


def test_status_change_during_batch_or_focused_evaluation_skips_stale_labels():
    pending_status = "pending|1|pending|||||102"
    same_second_new_request = TRUSTED_STATUS.rsplit("|", 1)[0] + "|103"
    for expected_head_sha in ("", "head"):
        for later_status in (pending_status, same_second_new_request):
            result, writes = run_labeler(
                status_line=TRUSTED_STATUS, later_status_line=later_status,
                expected_head_sha=expected_head_sha,
            )
            assert result.returncode == 0, result.stdout + result.stderr
            assert writes == []

        result, writes = run_labeler(
            status_line=pending_status, later_status_line=TRUSTED_STATUS,
            labels=["passed", "Merge Ready"], expected_head_sha=expected_head_sha,
        )
        assert result.returncode == 0, result.stdout + result.stderr
        assert writes == []

        result, writes = run_labeler(
            status_line=TRUSTED_STATUS, fail_later_status=True,
            expected_head_sha=expected_head_sha,
        )
        assert result.returncode == 0, result.stdout + result.stderr
        assert writes == []


def test_retargeting_during_evaluation_skips_stale_labels():
    for expected_head_sha in ("", "head"):
        for base, latest_base in (("master", "stack"), ("stack", "master")):
            result, writes = run_labeler(
                status_line=TRUSTED_STATUS, base=base, latest_base=latest_base,
                expected_head_sha=expected_head_sha,
            )
            assert result.returncode == 0, (base, result.stdout, result.stderr)
            assert writes == [], (base, writes)


def test_closed_pr_drops_only_unresolvable_status_labels():
    cases = (
        ("MERGED", ["passed", "pending", "Merge Ready"], ["pr edit 1 --repo example/repo --remove-label pending"]),
        ("CLOSED", ["failed", "pending", "Merge Ready"], ["pr edit 1 --repo example/repo --remove-label pending,Merge Ready"]),
        ("MERGED", ["passed", "Merge Ready"], []),
        ("CLOSED", ["failed"], []),
    )
    for state, labels, expected in cases:
        result, writes = run_labeler(status_line=TRUSTED_STATUS, state=state, labels=labels)
        assert result.returncode == 0, (state, result.stdout, result.stderr)
        assert writes == expected, (state, labels, writes)


def test_manual_codeql_does_not_gate_pr_labels():
    result, writes = run_labeler(
        status_line="pending|0|none|||||",
        checks=[{"name": "PR Summary", "app": {"slug": "github-actions"},
                 "status": "completed", "conclusion": "success"},
                {"name": "CodeQL Security Analysis", "app": {"slug": "github-actions"},
                 "status": "completed", "conclusion": "cancelled"}],
    )
    assert result.returncode == 0, result.stdout + result.stderr
    assert len(writes) == 1 and "--add-label passed,Merge Ready" in writes[0]

