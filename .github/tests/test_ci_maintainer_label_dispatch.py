#!/usr/bin/env python3
###############################################################
# Copyright (c) 2026 International Color Consortium.
# All rights reserved.
# https://color.org
#
# Intent: Verify maintainer-label PR validation dispatch boundaries.
###############################################################

import base64
import json
import os
import subprocess
import tempfile
from pathlib import Path

import pytest
import yaml


ROOT = Path(__file__).resolve().parents[2]


def load_workflow(name):
    return yaml.safe_load(
        (ROOT / ".github/workflows" / name).read_text(encoding="ascii")
    )


FORK_GUARDS = (
    "github.event.pull_request.head.repo.full_name == github.repository",
    "github.event.workflow_run.head_repository.full_name == github.repository",
)


def test_no_pull_request_job_starts_for_a_fork():
    # The trusted-base gate is the only job allowed to act on fork PRs; it
    # labels and rejects them without checking out fork code.
    allowed = {("ci-fork-automation-gate.yml", "reject-fork-automation")}
    pr_events = {"pull_request", "pull_request_target", "workflow_run"}
    for path in sorted((ROOT / ".github/workflows").glob("*.yml")):
        workflow = yaml.safe_load(path.read_text(encoding="utf-8"))
        triggers = workflow.get("on", workflow.get(True)) or {}
        if isinstance(triggers, str):
            triggers = {triggers: None}
        events = pr_events.intersection(triggers)
        if not events:
            continue
        jobs = workflow["jobs"]
        required = []
        if events - {"workflow_run"}:
            required.append(FORK_GUARDS[0])
        if "workflow_run" in events:
            required.append(FORK_GUARDS[1])
        guarded = {}

        def is_guarded(name):
            if name not in guarded:
                condition = str(jobs[name].get("if", ""))
                needs = jobs[name].get("needs", [])
                needs = [needs] if isinstance(needs, str) else needs
                guarded[name] = all(g in condition for g in required) or (
                    bool(needs) and "always()" not in condition
                    and any(is_guarded(need) for need in needs)
                )
            return guarded[name]

        for name in jobs:
            if (path.name, name) in allowed:
                continue
            assert is_guarded(name), f"{path.name}:{name} can start for a fork PR"


def test_maintainer_label_dispatch_is_trusted_and_one_shot():
    workflow = load_workflow("ci-maintainer-pr-dispatch.yml")
    triggers = workflow.get("on", workflow.get(True))
    assert triggers["pull_request_target"]["types"] == ["labeled"]
    # Independent label events must reach the dispatcher even when several
    # controls are applied before any prior run has started.
    assert "concurrency" not in workflow

    dispatch = workflow["jobs"]["dispatch"]
    assert "ci:run-auto" in dispatch["if"]
    assert dispatch["permissions"] == {
        "actions": "write",
        "pull-requests": "write",
        "statuses": "write",
    }

    step = dispatch["steps"][0]
    run = step["run"]
    assert "admin|maintain|write" in run
    assert 'head_repository" != "$GH_REPOSITORY"' in run
    assert 'head_sha" != "$EVENT_HEAD_SHA"' in run
    assert "gh workflow run ci-pr-action.yml" in run
    assert "gh workflow run update-labels.yml" in run
    assert "--ref master" in run
    assert "head_ref=" not in run
    assert "-f pr_number=\"$PR_NUMBER\"" in run
    assert "-f expected_head_sha=\"$EVENT_HEAD_SHA\"" in run
    assert '-f request_status_id="$request_status_id"' in run
    assert "ci:docker" not in workflow["jobs"]["dispatch"]["if"]
    assert "ci:docker" not in run
    assert "gh workflow run ci-docker.yml" not in run
    assert "--remove-label \"$EVENT_LABEL\"" in run


SHA = "a" * 40


def run_label_dispatch(label, *, labels=None, permission="write", head=SHA,
                       head_repository="example/repo"):
    workflow = load_workflow("ci-maintainer-pr-dispatch.yml")
    run = workflow["jobs"]["dispatch"]["steps"][0]["run"]
    mock = r'''
git() { return 0; }
gh() {
  case "$*" in
    "api repos/example/repo/collaborators/xsscx/permission --jq .permission")
      printf '%s\n' "$ACTOR_PERMISSION" ;;
    "api repos/example/repo/pulls/123")
      printf '%s\n' "$PR_JSON" ;;
    "api --method POST repos/example/repo/statuses/"*)
      printf '%s\n' "$*" >> "$CALL_LOG"
      printf '555\n' ;;
    "workflow run "*|"pr edit "*)
      printf '%s\n' "$*" >> "$CALL_LOG" ;;
    *)
      printf 'Unexpected gh call: %s\n' "$*" >&2
      return 2 ;;
  esac
}
'''
    with tempfile.TemporaryDirectory() as temp:
        log = Path(temp) / "calls"
        env = dict(
            os.environ,
            BASH_ENV="/dev/null",
            GH_TOKEN="test-token",
            GH_REPOSITORY="example/repo",
            PR_NUMBER="123",
            EVENT_ACTOR="xsscx",
            EVENT_HEAD_SHA=SHA,
            EVENT_LABEL=label,
            RUN_URL="https://example.test/run/1",
            ACTOR_PERMISSION=permission,
            CALL_LOG=str(log),
            PR_JSON=json.dumps({
                "state": "open",
                "base": {"ref": "master"},
                "head": {"repo": {"full_name": head_repository}, "sha": head},
                "labels": [{"name": name} for name in (labels or [label])],
            }),
        )
        result = subprocess.run(
            ["bash", "--noprofile", "--norc", "-c", mock + run],
            env=env, capture_output=True, text=True,
        )
        return result, log.read_text().splitlines() if log.exists() else []


@pytest.mark.parametrize(
    ("label", "scope", "fast_lane"),
    [
        ("ci:run-auto", "auto", False),
        ("ci:full", "full", False),
        ("ci:fast-lane", "fast-lane", True),
        ("ci:no-windows", "fast-lane", True),
        ("ci:warnings-fail", "fast-lane", True),
    ],
)
def test_each_ci_control_label_dispatches_exact_head(label, scope, fast_lane):
    result, calls = run_label_dispatch(label)
    assert result.returncode == 0, result.stdout + result.stderr
    summary = next(call for call in calls if "context=PR Summary" in call)
    assert "state=pending" in summary
    refresh = next(call for call in calls if "workflow run update-labels.yml" in call)
    assert "--ref master" in refresh
    assert "-f pr_number=123" in refresh
    assert f"-f expected_head_sha={SHA}" in refresh
    validation = next(call for call in calls if "workflow run ci-pr-action.yml" in call)
    assert "--ref master" in validation
    assert "-f pr_number=123" in validation
    assert f"-f expected_head_sha={SHA}" in validation
    assert "-f request_status_id=555" in validation
    assert f"-f ci_scope={scope}" in validation
    if fast_lane:
        assert "-f include_windows=false" in validation
        assert "-f warning_policy=fail" in validation
    assert calls[-1].endswith("--remove-label " + label)


def test_skip_records_pending_without_success_or_dispatch():
    result, calls = run_label_dispatch("ci:skip")
    assert result.returncode == 0, result.stdout + result.stderr
    assert "no validation dispatched" in result.stdout
    assert any("context=PR Summary" in call and "state=pending" in call
               for call in calls)
    assert any("workflow run update-labels.yml" in call for call in calls)
    assert not any("workflow run ci-pr-action.yml" in call for call in calls)
    assert not any("workflow run ci-docker.yml" in call for call in calls)
    assert not any("state=success" in call for call in calls)


@pytest.mark.parametrize(
    ("permission", "head", "head_repository"),
    [
        ("read", SHA, "example/repo"),
        ("write", "b" * 40, "example/repo"),
        ("write", SHA, "other/repo"),
    ],
)
def test_untrusted_or_stale_label_is_rejected_without_mutation(
    permission, head, head_repository,
):
    result, calls = run_label_dispatch(
        "ci:full", permission=permission, head=head,
        head_repository=head_repository,
    )
    assert result.returncode != 0
    assert calls == []


def test_codeql_runs_only_on_manual_dispatch():
    workflow = load_workflow("ci-codeql-security.yml")
    triggers = workflow.get("on", workflow.get(True))
    assert set(triggers) == {"workflow_dispatch"}
    analyze = workflow["jobs"]["analyze"]
    assert analyze["if"] == "github.event_name == 'workflow_dispatch'"
    assert analyze["name"] == "CodeQL Security Analysis"
    helpers = next(step for step in analyze["steps"]
                   if step["name"] == "Checkout trusted security helpers")
    assert helpers["with"]["ref"] == "${{ github.sha }}"
    assert helpers["with"]["persist-credentials"] is False


def test_dispatch_pr_number_resolves_the_exact_head_for_every_scope():
    workflow = load_workflow("ci-pr-action.yml")
    jobs = workflow["jobs"]
    resolve = jobs["resolve-target"]
    assert resolve["uses"] == "./.github/workflows/_resolve-ci-target.yml"
    assert "inputs.expected_head_sha" in resolve["with"]["target_ref"]
    assert "inputs.pr_number != ''" in resolve["with"]["validate_pr"]
    triggers = workflow.get("on", workflow.get(True))
    assert triggers["workflow_dispatch"]["inputs"]["expected_head_sha"]["type"] == "string"
    assert 'PR #{0} @ {1}' in workflow["run-name"]

    detect = jobs["detect-src"]
    assert detect["needs"] == "resolve-target"
    assert detect["outputs"]["target_sha"] == "${{ needs.resolve-target.outputs.target_sha }}"
    assert detect["outputs"]["base_sha"] == "${{ needs.resolve-target.outputs.base_sha }}"
    for gate in ("preflight", "risk-analysis"):
        assert jobs[gate]["needs"] == ["detect-src"]
        assert "if" not in jobs[gate]
        assert gate in jobs["finalize"]["needs"]
    for name, job in jobs.items():
        if name != "resolve-target" and "uses" in job:
            args = {k.replace("-", "_"): v for k, v in job["with"].items()}
            assert args["target_sha"] == "${{ needs.detect-src.outputs.target_sha }}"
            if name in {"preflight", "risk-analysis", "gcc15-lto-ci", "macos-release-lto", "win-ci"}:
                assert args["base_sha"] == "${{ needs.detect-src.outputs.base_sha }}"
        for step in job.get("steps", []):
            if step.get("uses", "").startswith("actions/checkout@"):
                assert job["cache-mode"] == "none"
                assert step["with"]["persist-credentials"] is False
                source = "resolve-target" if name in {"detect-src", "finalize"} else "detect-src"
                key = "base_sha" if step["with"].get("path") else "target_sha"
                if name in {"setup", "finalize"}:
                    assert key == "base_sha"
                assert step["with"]["ref"] == "${{ needs." + source + ".outputs." + key + " }}"
    final = jobs["finalize"]["steps"]
    assert "needs.resolve-target.result != 'success'" in final[0]["if"]
    assert final[-1]["env"]["TARGET_SHA"] == "${{ needs.resolve-target.outputs.target_sha }}"


@pytest.mark.skipif(os.name == "nt", reason="PR Summary runs on Ubuntu")
def test_pr_summary_cannot_pass_without_the_trusted_sanitizer(tmp_path):
    steps = load_workflow("ci-pr-action.yml")["jobs"]["finalize"]["steps"]
    details = next(step for step in steps if step["name"] == "PR Details")
    env = dict(
        PATH=os.environ["PATH"], BASH_ENV=os.devnull, GIT_CONFIG_GLOBAL=str(tmp_path / "gitconfig"),
        GITHUB_WORKSPACE=str(tmp_path), GITHUB_STEP_SUMMARY=str(tmp_path / "summary"),
        GITHUB_HEAD_REF="topic\u200b", RESOLVE_RESULT="success", DETECT_RESULT="success",
        SETUP_RESULT="success", PREFLIGHT_RESULT="success", RISK_RESULT="success",
    )
    result = subprocess.run(
        ["bash", "--noprofile", "--norc", "-c", details["run"]], cwd=tmp_path,
        env=env, capture_output=True, text=True,
    )
    assert result.returncode != 0
    assert "sanitize-sed.sh" in result.stderr


@pytest.fixture
def ci_target(tmp_path):
    if os.name == "nt":
        pytest.skip("The resolver runs on an Ubuntu runner")
    repository = "InternationalColorConsortium/iccDEV"
    step, = load_workflow("_resolve-ci-target.yml")["jobs"]["resolve"]["steps"]
    remote = tmp_path / "origin.git"
    remote.mkdir()
    output = tmp_path / "output"
    env = {
        "PATH": f"{tmp_path}:{os.environ['PATH']}",
        "BASH_ENV": os.devnull,
        "RUNNER_TEMP": str(tmp_path),
        "GITHUB_OUTPUT": str(output),
        "CI_REPOSITORY": repository,
        "GIT_CONFIG_GLOBAL": str(tmp_path / "gitconfig"),
        "GIT_CONFIG_NOSYSTEM": "1",
        "GIT_NO_LAZY_FETCH": "1",
        "GIT_ALLOW_PROTOCOL": "file",
    }

    def git(*args):
        return subprocess.run(
            ["git", *args], cwd=remote, env=env, input="", text=True,
            check=True, capture_output=True,
        ).stdout.strip()

    git("init", "--bare", "--quiet", "--initial-branch=master")
    git("config", "--global", f"url.{remote.as_uri()}.insteadOf", f"https://github.com/{repository}.git")
    git("config", "uploadpack.allowFilter", "true")
    git("config", "user.name", "CI")
    git("config", "user.email", "ci@example.test")
    tree = git("mktree")
    base = git("commit-tree", tree, "-m", "base")
    head = git("commit-tree", tree, "-p", base, "-m", "head")
    pull_only = git("commit-tree", tree, "-p", base, "-m", "pull only")
    git("update-ref", "refs/heads/master", base)
    git("update-ref", "refs/heads/topic", head)
    git("update-ref", "refs/tags/topic", base)
    git("tag", "-a", "release", "-m", "release", head)
    git("update-ref", "refs/pull/42/head", pull_only)
    gh = tmp_path / "gh"
    gh.write_text(
        f'#!/bin/sh\n[ "$*" = "api repos/{repository}/pulls/42" ] || exit 1\n'
        'printf "%s\\n" "$PR_JSON"\n', encoding="ascii",
    )
    gh.chmod(0o700)
    pr = {
        "state": "open",
        "head": {"repo": {"full_name": repository}, "sha": head, "ref": "topic\u200b"},
        "base": {"repo": {"full_name": repository}, "sha": base, "ref": "master"},
    }

    def resolve(target, helper="master", *, number="", validate=False, require=False):
        output.unlink(missing_ok=True)
        result = subprocess.run(
            ["bash", "--noprofile", "--norc", "-c", step["run"]], cwd=tmp_path,
            env=dict(env, CI_TARGET_REF=target, CI_BASE_REF=helper, CI_PR_NUMBER=number,
                     CI_REQUIRE_PR=str(require).lower(), CI_VALIDATE_PR=str(validate).lower(),
                     PR_JSON=json.dumps(pr)), text=True, capture_output=True,
        )
        if result.returncode:
            assert not output.exists(), "Failed resolution must not publish checkout revisions"
            return result, {}
        return result, dict(line.split("=", 1) for line in output.read_text().splitlines())

    return resolve, pr, pull_only


def test_ci_target_resolves_only_unambiguous_owned_commits(ci_target):
    resolve, pr, pull_only = ci_target
    head, base = pr["head"]["sha"], pr["base"]["sha"]
    for ref in ("refs/heads/topic", "release", head):
        result, values = resolve(ref, "refs/tags/topic")
        assert result.returncode == 0, result.stderr
        assert values == {"target_sha": head, "base_sha": base}
    for ref in ("", "topic", "missing", "refs/pull/42/head", "master~1", pull_only):
        assert resolve(ref)[0].returncode != 0, ref
    assert resolve(head, pull_only)[0].returncode != 0
    assert resolve("", require=True)[0].returncode != 0


def test_manual_risk_uses_the_selected_pr_ref_names(ci_target):
    resolve, pr, _ = ci_target
    result, values = resolve("", number="42", require=True)
    assert result.returncode == 0, result.stderr
    assert values["target_sha"] == pr["head"]["sha"]
    jobs = load_workflow("ci-pr-risk-security-analysis.yml")["jobs"]
    for side in ("head", "base"):
        key = f"{side}_ref_b64"
        assert base64.b64decode(values[key]).decode() == pr[side]["ref"]
        for job in ("workflow-security-audit", "windows-security-audit"):
            var = f"PR_{key.upper()}"
            step = next(s for s in jobs[job]["steps"] if var in s.get("env", {}))
            assert f"needs.resolve-target.outputs.{key}" in step["env"][var]


def test_ci_dispatch_pins_pr_metadata_and_preserves_ref_bytes(ci_target):
    resolve, pr, _ = ci_target
    head, base = pr["head"]["sha"], pr["base"]["sha"]
    result, values = resolve(head, "", number="42", validate=True)
    assert result.returncode == 0, result.stderr
    assert values["target_sha"] == head and values["base_sha"] == base
    for side in ("head", "base"):
        assert base64.b64decode(values[f"{side}_ref_b64"]).decode() == pr[side]["ref"]
    # An event keeps its own base even if master advances before the API read.
    pr["base"]["sha"] = head
    assert resolve(head, base, number="42", validate=True)[1]["base_sha"] == base
    pr["base"]["sha"] = base
    for target in ("", "refs/heads/topic", base):
        assert resolve(target, "", number="42", validate=True)[0].returncode != 0
    for parent, key, invalid in (
        (pr, "state", "closed"), (pr["base"], "ref", "other"),
        (pr["base"], "sha", "master"), (pr["head"], "ref", ""),
        (pr["head"], "repo", None), (pr["base"]["repo"], "full_name", "other/repo"),
        (pr["head"]["repo"], "full_name", "other/repo"),
    ):
        original = parent[key]
        parent[key] = invalid
        assert resolve(head, "", number="42", validate=True)[0].returncode != 0, key
        parent[key] = original
