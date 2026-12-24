#!/usr/bin/env bash
###############################################################
#
# Copyright (c) 2026 International Color Consortium.
#                 All rights reserved.
#                 https://color.org
#
# Intent: Allow verified archives and digest-pinned validated-image build caches.
#
###############################################################
set -euo pipefail

if [ "$#" -eq 0 ]; then
  echo "Usage: check-workflow-cache-policy.sh WORKFLOW.yml|WORKFLOW_DIR [...]" >&2
  exit 2
fi

failures=0
workflow_files=()
matches_file=$(mktemp "${TMPDIR:-/tmp}/iccdev-cache-policy.XXXXXX")
trap 'rm -f "$matches_file"' EXIT

for item in "$@"; do
  if [ -d "$item" ]; then
    directory_workflows=$(find "$item" -maxdepth 1 -type f \( -name '*.yml' -o -name '*.yaml' \) | sort)
    while IFS= read -r workflow; do
      [ -n "$workflow" ] || continue
      workflow_files+=("$workflow")
    done <<< "$directory_workflows"
  else
    workflow_files+=("$item")
  fi
done

if [ "${#workflow_files[@]}" -eq 0 ]; then
  echo "[FAIL] No workflow files found" >&2
  exit 1
fi

for workflow in "${workflow_files[@]}"; do
  workflow_failures=0
  if [ ! -f "$workflow" ]; then
    echo "[FAIL] Workflow file not found: $workflow" >&2
    failures=$((failures + 1))
    continue
  fi

  # Capture the scanner result before reading it. Process substitution can
  # allow a false [OK] result, while a heredoc inside command substitution is
  # not parsed reliably by macOS Bash 3.2.
  if ! python3 - "$workflow" > "$matches_file" <<'PY'
import json
import re
import sys
from pathlib import Path


TRUSTED_CACHE_SAVE_EVENTS = {"push", "schedule", "workflow_dispatch"}


def code_lines(path):
    lines = Path(path).read_text(encoding="utf-8").splitlines()
    in_run = False
    run_indent = 0
    for number, line in enumerate(lines, start=1):
        indent = len(line) - len(line.lstrip(" "))
        if in_run:
            if line.strip() and indent <= run_indent:
                in_run = False
            else:
                continue
        if re.match(r"^\s*run:\s*[|>]", line):
            in_run = True
            run_indent = indent
            continue
        yield number, line.split("#", 1)[0].rstrip(), lines


def step_bounds(lines, member_index):
    member = lines[member_index]
    member_indent = len(member) - len(member.lstrip(" "))
    if member.lstrip().startswith("- "):
        step_indent = member_indent
        start = member_index
    else:
        step_indent = max(0, member_indent - 2)
        start = member_index
        for index in range(member_index - 1, -1, -1):
            candidate = lines[index]
            indent = len(candidate) - len(candidate.lstrip(" "))
            if candidate.strip() and indent < step_indent:
                break
            if (
                candidate.strip()
                and indent == step_indent
                and candidate.lstrip().startswith("- ")
            ):
                start = index
                break

    end = member_index + 1
    while end < len(lines):
        candidate = lines[end]
        indent = len(candidate) - len(candidate.lstrip(" "))
        if candidate.strip() and (
            indent < step_indent
            or (indent == step_indent and candidate.lstrip().startswith("- "))
        ):
            break
        end += 1
    return start, end


def step_window(lines, action_index):
    start, end = step_bounds(lines, action_index)
    return "\n".join(lines[start:end])


def steps_block_bounds(lines, member_index):
    member_indent = len(lines[member_index]) - len(lines[member_index].lstrip(" "))
    block_start = 0
    block_indent = -1
    for index in range(member_index - 1, -1, -1):
        candidate = lines[index]
        indent = len(candidate) - len(candidate.lstrip(" "))
        if indent < member_indent and re.match(r"^\s*steps:\s*$", candidate):
            block_start = index + 1
            block_indent = indent
            break

    block_end = len(lines)
    if block_indent >= 0:
        for index in range(member_index + 1, len(lines)):
            candidate = lines[index]
            indent = len(candidate) - len(candidate.lstrip(" "))
            if candidate.strip() and indent <= block_indent:
                block_end = index
                break
    return block_start, block_end


def steps_in_same_job(lines, member_index):
    block_start, block_end = steps_block_bounds(lines, member_index)
    current_start, _ = step_bounds(lines, member_index)
    step_indent = len(lines[current_start]) - len(lines[current_start].lstrip(" "))
    index = block_start
    while index < block_end:
        candidate = lines[index]
        indent = len(candidate) - len(candidate.lstrip(" "))
        if (
            candidate.strip()
            and indent == step_indent
            and candidate.lstrip().startswith("- ")
        ):
            _, end = step_bounds(lines, index)
            yield index, min(end, block_end), "\n".join(lines[index:min(end, block_end)])
            index = max(end, index + 1)
            continue
        index += 1


def scalar(window, name):
    lines = window.splitlines()
    for index, line in enumerate(lines):
        block = re.match(
            rf"^(\s+)(-\s+)?{re.escape(name)}:\s*[|>][-+]?\s*$",
            line,
        )
        if not block:
            continue
        base_indent = len(block.group(1)) + len(block.group(2) or "")
        values = []
        for candidate in lines[index + 1:]:
            indent = len(candidate) - len(candidate.lstrip(" "))
            if candidate.strip() and indent <= base_indent:
                break
            if candidate.strip():
                values.append(candidate.strip())
        return " ".join(values)

    match = re.search(
        rf"(?m)^\s+(?:-\s+)?{re.escape(name)}:\s*(\S[^\r\n]*)$",
        window,
    )
    if match:
        value = match.group(1).strip()
        if len(value) >= 2 and value[0] == value[-1] and value[0] in {"'", '"'}:
            value = value[1:-1]
        return value
    return ""


def decode_yaml_scalar(value):
    value = value.strip()
    if len(value) >= 2 and value[0] == value[-1] == '"':
        return json.loads(value)
    if len(value) >= 2 and value[0] == value[-1] == "'":
        return value[1:-1].replace("''", "'")
    return value


def quoted_scalar_starts(value, index):
    previous = value[:index].rstrip()
    if not previous or previous[-1] in "[{,:":
        return True
    if previous[-1] != "?":
        return False
    before_indicator = previous[:-1].rstrip()
    return not before_indicator or before_indicator[-1] in "[{,"


def top_level_separator_index(value, separator):
    depth = 0
    quote = ""
    escaped = False
    for index, character in enumerate(value):
        if quote:
            if escaped:
                escaped = False
            elif character == "\\" and quote == '"':
                escaped = True
            elif (
                character == quote == "'"
                and index + 1 < len(value)
                and value[index + 1] == "'"
            ):
                escaped = True
            elif character == quote:
                quote = ""
            continue
        if character in {"'", '"'} and quoted_scalar_starts(value, index):
            quote = character
        elif character in "[{":
            depth += 1
        elif character in "]}":
            depth = max(0, depth - 1)
        elif character == separator and depth == 0:
            return index
    return -1


def split_top_level(value, separator):
    parts = []
    start = 0
    while start <= len(value):
        relative = top_level_separator_index(value[start:], separator)
        if relative < 0:
            parts.append(value[start:].strip())
            break
        end = start + relative
        parts.append(value[start:end].strip())
        start = end + 1
    return [part for part in parts if part]


def flow_depth(value):
    depth = 0
    quote = ""
    escaped = False
    for index, character in enumerate(value):
        if quote:
            if escaped:
                escaped = False
            elif character == "\\" and quote == '"':
                escaped = True
            elif (
                character == quote == "'"
                and index + 1 < len(value)
                and value[index + 1] == "'"
            ):
                escaped = True
            elif character == quote:
                quote = ""
            continue
        if character in {"'", '"'} and quoted_scalar_starts(value, index):
            quote = character
        elif character in "[{":
            depth += 1
        elif character in "]}":
            depth -= 1
    return depth


def inline_trigger_names(value):
    value = value.strip()
    if value.startswith("[") and value.endswith("]"):
        return {
            decode_yaml_scalar(item)
            for item in split_top_level(value[1:-1], ",")
        }
    if value.startswith("{") and value.endswith("}"):
        names = set()
        for item in split_top_level(value[1:-1], ","):
            separator = top_level_separator_index(item, ":")
            if separator >= 0:
                names.add(decode_yaml_scalar(item[:separator]))
            else:
                names.add(decode_yaml_scalar(item))
        return names
    return {decode_yaml_scalar(value)} if value else set()


def workflow_trigger_names(text):
    lines = text.splitlines()
    root_indents = [
        len(line) - len(line.lstrip(" "))
        for line in lines
        if line.strip()
        and line.strip() not in {"---", "..."}
        and not line.lstrip().startswith("%")
    ]
    if not root_indents:
        return set()
    root_indent = min(root_indents)

    on_index = -1
    on_value = ""
    for index, line in enumerate(lines):
        indent = len(line) - len(line.lstrip(" "))
        if indent != root_indent:
            continue
        entry = line.strip()
        separator = top_level_separator_index(entry, ":")
        if separator >= 0 and decode_yaml_scalar(entry[:separator]) == "on":
            on_index = index
            on_value = entry[separator + 1:].strip()
            break
    if on_index < 0:
        return set()

    if on_value:
        while flow_depth(on_value) > 0 and on_index + 1 < len(lines):
            on_index += 1
            on_value += " " + lines[on_index].strip()
        return inline_trigger_names(on_value)

    first_child = next(
        (
            index
            for index in range(on_index + 1, len(lines))
            if lines[index].strip()
        ),
        -1,
    )
    if first_child < 0:
        return set()
    first_indent = len(lines[first_child]) - len(lines[first_child].lstrip(" "))
    if first_indent <= root_indent:
        return set()
    first_value = lines[first_child].strip()
    if first_value.startswith(("{", "[")):
        flow_value = first_value
        flow_index = first_child
        while flow_depth(flow_value) > 0 and flow_index + 1 < len(lines):
            flow_index += 1
            flow_value += " " + lines[flow_index].strip()
        return inline_trigger_names(flow_value)

    names = set()
    event_indent = None
    for line in lines[on_index + 1:]:
        if not line.strip():
            continue
        indent = len(line) - len(line.lstrip(" "))
        if indent <= root_indent:
            break
        if event_indent is None:
            event_indent = indent
        if indent != event_indent:
            continue
        entry = line.strip()
        if entry.startswith("- "):
            entry = entry[2:].strip()
        separator = top_level_separator_index(entry, ":")
        if separator >= 0:
            entry = entry[:separator]
        names.add(decode_yaml_scalar(entry))
    return names


def workflow_has_only_trusted_triggers(text):
    # Only simple literal trigger declarations waive the per-step event guard.
    # More complex YAML keeps the existing explicit-condition requirement.
    roots = []
    seen = set()
    document_started = False
    root_keys = {
        "name", "run-name", "on", "permissions", "env", "defaults",
        "concurrency", "jobs",
    }
    lines = text.splitlines()
    for index, line in enumerate(lines):
        if not line.strip() or line[0].isspace():
            continue
        if line == "---" and not roots and not document_started:
            document_started = True
            continue
        separator = top_level_separator_index(line, ":")
        if separator < 0:
            return False
        key = decode_yaml_scalar(line[:separator])
        if key not in root_keys or key in seen:
            return False
        seen.add(key)
        roots.append((index, key, line[separator + 1:].strip()))

    for position, (start, key, value) in enumerate(roots):
        if key != "on":
            continue
        end = roots[position + 1][0] if position + 1 < len(roots) else len(lines)
        children = [line for line in lines[start + 1:end] if line.strip()]
        if value:
            return not children and decode_yaml_scalar(value) in TRUSTED_CACHE_SAVE_EVENTS
        events = set()
        for line in children:
            if not line.startswith("  ") or line[2:3].isspace():
                return False
            separator = top_level_separator_index(line, ":")
            if separator < 0:
                return False
            event = decode_yaml_scalar(line[:separator])
            options = line[separator + 1:].strip()
            if (
                event not in TRUSTED_CACHE_SAVE_EVENTS or event in events
                or options not in {"", "{}", "null", "~"}
            ):
                return False
            events.add(event)
        return bool(events)
    return False


def digest_env_names(workflow_text, digest):
    return set(re.findall(
        rf"(?mi)^\s*([A-Z][A-Z0-9_]*SHA256):\s*['\"]?{re.escape(digest)}['\"]?\s*$",
        workflow_text,
    ))


def first_archive_use(text):
    matches = [
        re.search(r"\btar\s+(?:-[^\s]*x[^\s]*|[^\s]*x[^\s]*)", text, re.I),
        re.search(r"\bExpand-Archive\b", text, re.I),
        re.search(r"\bunzip\b", text, re.I),
    ]
    positions = [match.start() for match in matches if match]
    return min(positions) if positions else None


def bash_archive_verification(text, archive_name, digest, workflow_text):
    checksum = re.search(r"\bsha256sum\b[^\r\n]*\s-c(?:\s|$)", text, re.I)
    if not checksum or not re.search(r"(?m)^\s*set\s+-[^\r\n]*e", text[:checksum.start()]):
        return False

    archive_vars = set(re.findall(
        rf"(?m)^\s*([A-Za-z_][A-Za-z0-9_]*)\s*=\s*[^\r\n]*{re.escape(archive_name)}",
        text,
    ))
    digest_vars = set(re.findall(
        rf"(?m)^\s*([A-Za-z_][A-Za-z0-9_]*)\s*=\s*['\"]?{re.escape(digest)}['\"]?\s*$",
        text,
    ))
    digest_vars.update(digest_env_names(workflow_text, digest))
    line_start = text.rfind("\n", 0, checksum.start()) + 1
    command = text[line_start:text.find("\n", checksum.end())]
    archive_bound = archive_name in command or any(
        re.search(rf"\$(?:\{{{re.escape(name)}\}}|{re.escape(name)}\b)", command)
        for name in archive_vars
    )
    digest_bound = digest in command or any(
        re.search(rf"\$(?:\{{{re.escape(name)}\}}|{re.escape(name)}\b)", command)
        for name in digest_vars
    )
    if not archive_bound or not digest_bound or "|| true" in command:
        return False

    use_position = first_archive_use(text)
    return use_position is None or checksum.start() < use_position


def powershell_archive_verification(text, archive_name, digest, workflow_text):
    checksum = re.search(
        r"\$([A-Za-z_][A-Za-z0-9_]*)\s*=\s*"
        r"\(Get-FileHash\b([^\r\n]*)\)\.Hash",
        text,
        re.I,
    )
    if not checksum or archive_name not in text[:checksum.end()]:
        return False
    if not re.search(r"\$ErrorActionPreference\s*=\s*['\"]Stop['\"]", text[:checksum.start()], re.I):
        return False

    archive_vars = set(re.findall(
        rf"(?mi)^\s*\$([A-Za-z_][A-Za-z0-9_]*)\s*=\s*[^\r\n]*{re.escape(archive_name)}",
        text,
    ))
    hash_arguments = checksum.group(2)
    if archive_name not in hash_arguments and not any(
        re.search(rf"\${re.escape(name)}\b", hash_arguments, re.I)
        for name in archive_vars
    ):
        return False

    expected_vars = digest_env_names(workflow_text, digest)
    if not expected_vars:
        return False
    actual_var = checksum.group(1)
    expected_pattern = "|".join(re.escape(name) for name in sorted(expected_vars))
    comparison = re.search(
        rf"if\s*\(\s*\${re.escape(actual_var)}\s*-ne\s*"
        rf"\$env:(?:{expected_pattern})\s*\)\s*{{(?P<body>.*?)}}",
        text[checksum.end():],
        re.I | re.S,
    )
    if not comparison or not re.search(r"\bthrow\b", comparison.group("body"), re.I):
        return False

    use_position = first_archive_use(text)
    return use_position is None or checksum.start() < use_position


def verification_step_is_required(text):
    if scalar(text, "if"):
        return False
    continue_on_error = scalar(text, "continue-on-error").lower()
    return continue_on_error in {"", "false"}


def step_can_run_after_failure(text):
    condition = scalar(text, "if")
    return bool(re.search(r"\b(?:always|failure|cancelled)\s*\(", condition))


def archive_verification_exists(lines, action_index, operation, path, digest, workflow_text):
    archive_name = path.rsplit("/", 1)[-1]
    if not archive_name or "${{" in archive_name or not re.search(
        r"\.(?:zip|tar\.gz|tgz|tar\.xz)$", archive_name, re.I
    ):
        return False

    action_start, action_end = step_bounds(lines, action_index)
    verified_before_use = False
    for start, end, text in steps_in_same_job(lines, action_index):
        if operation == "restore" and start < action_end:
            continue
        if operation == "save" and end > action_start:
            continue
        verified = verification_step_is_required(text) and (
            bash_archive_verification(text, archive_name, digest, workflow_text)
            or powershell_archive_verification(
                text, archive_name, digest, workflow_text
            )
        )
        if verified:
            verified_before_use = True
        if first_archive_use(text) is not None:
            if not verified_before_use or step_can_run_after_failure(text):
                return False
    return verified_before_use


def cache_action_findings(
    window, action, workflow_text, restore_ids, lines, action_index,
    trusted_workflow_triggers,
):
    findings = []
    action_match = re.fullmatch(
        r"actions/cache/(restore|save)@([0-9a-f]{40})",
        action,
    )
    if not action_match:
        return ["actions/cache must use restore or save pinned to a lowercase commit SHA"]

    operation = action_match.group(1)
    path = scalar(window, "path")
    key = scalar(window, "key")
    if not re.fullmatch(r"(?:/|\$\{\{ runner\.temp \}\}/)[^\r\n]+\.(?:zip|tar\.gz|tgz|tar\.xz)", path):
        findings.append("cache path must name one immutable archive file")
    digest_match = re.search(r"(?:^|[-_])([0-9a-f]{64})(?:$|[-_])", key)
    if "${{" in key or not digest_match:
        findings.append("cache key must be literal and contain the archive SHA-256")
    elif not archive_verification_exists(
        lines,
        action_index,
        operation,
        path,
        digest_match.group(1),
        workflow_text,
    ):
        findings.append("cached archive SHA-256 must be verified before extraction or saving")

    if operation == "save":
        condition = scalar(window, "if")
        trusted_term = (
            r"github\.event_name\s*==\s*['\"]"
            r"(?:push|schedule|workflow_dispatch)['\"]"
        )
        named_events = set(re.findall(
            r"github\.event_name\s*==\s*['\"]([a-z_]+)['\"]",
            condition,
        ))
        trusted_expression = (
            rf"(?:{trusted_term}|"
            rf"\({trusted_term}(?:\s*\|\|\s*{trusted_term})*\))"
        )
        restore_miss = (
            r"steps\.([A-Za-z0-9_-]+)\.outputs\.cache-hit\s*!=\s*['\"]true['\"]"
        )
        safe_save_condition = rf"{trusted_expression}\s*&&\s*{restore_miss}"
        workflow_guarded_save = (
            trusted_workflow_triggers
            and re.fullmatch(restore_miss, condition) is not None
        )
        valid_save_condition = False
        if workflow_guarded_save:
            valid_save_condition = True
        elif "github.event_name" not in condition or not named_events:
            findings.append("cache save requires an explicit trusted-event condition")
        elif not named_events <= TRUSTED_CACHE_SAVE_EVENTS:
            findings.append("cache save condition includes an untrusted event")
        elif not re.fullmatch(safe_save_condition, condition):
            findings.append(
                "cache save condition must contain only trusted-event equality checks "
                "and a restore miss check"
            )
        else:
            valid_save_condition = True
        if valid_save_condition:
            restore_id = re.search(restore_miss, condition).group(1)
            restore_indexes = restore_ids.get(restore_id, [])
            matching_restore = any(
                restore_index < action_index
                and steps_block_bounds(lines, restore_index)
                == steps_block_bounds(lines, action_index)
                for restore_index in restore_indexes
            )
            if not matching_restore:
                findings.append(
                    "cache save miss check must reference an actions/cache/restore step id"
                )
    return findings


workflow = Path(sys.argv[1])
workflow_text = workflow.read_text(encoding="utf-8")
outside_run = list(code_lines(workflow))
outside_text = "\n".join(code for _, code, _ in outside_run)
try:
    trusted_workflow_triggers = workflow_has_only_trusted_triggers(outside_text)
except ValueError:
    # Unsupported YAML scalar syntax cannot waive the explicit save guard.
    trusted_workflow_triggers = False
restore_ids = {}
for number, code, lines in outside_run:
    if re.match(r"(?:-\s*)?uses:\s*actions/cache/restore@", code.strip(), re.I):
        restore_id = scalar(step_window(lines, number - 1), "id")
        if restore_id:
            restore_ids.setdefault(restore_id, []).append(number - 1)
low_trust_names = {"pull_request_target", "workflow_run", "issue_comment", "issues"}
low_trust_trigger = bool(workflow_trigger_names(outside_text) & low_trust_names)
write_scopes = (
    r"(?:contents|packages|attestations|artifact-metadata|id-token|actions|"
    r"pull-requests|issues|statuses|checks|deployments|pages)"
)
write_boundary = re.search(
    rf"(?m)^\s+['\"]?{write_scopes}['\"]?:\s*['\"]?write['\"]?\s*$",
    outside_text,
) or re.search(
    rf"(?m)^\s*['\"]?permissions['\"]?:\s*['\"]?write-all['\"]?\s*$",
    outside_text,
) or re.search(
    rf"(?m)^\s*['\"]?permissions['\"]?:\s*\{{[^\r\n]*"
    rf"['\"]?{write_scopes}['\"]?\s*:\s*['\"]?write['\"]?"
    rf"(?=\s*[,}}])",
    outside_text,
)
safe_docker_cache_contract = (
    not low_trust_trigger
    and re.search(r"(?m)^\s{2}workflow_dispatch:\s*$", outside_text)
    and "docker buildx imagetools inspect" in workflow_text
    and "source=type=registry,ref=%s@%s" in workflow_text
    and re.search(
        r'cache_digest"\s*=~\s*\^sha256:\[0-9a-f\]\{64\}\$',
        workflow_text,
    )
    and (
        "no-cache: ${{ !inputs.use_build_cache || "
        "steps.cache.outputs.source == '' }}" in workflow_text
    )
)
for number, code, lines in outside_run:
    stripped = code.strip()
    action_match = re.match(r"(?:-\s*)?uses:\s*(actions/cache(?:/[^@]+)?@\S+)", stripped, re.I)
    if action_match:
        window = step_window(lines, number - 1)
        if low_trust_trigger:
            print(f"{number}: actions/cache is forbidden on low-trust triggers")
        if write_boundary:
            print(f"{number}: actions/cache is forbidden in a write-capable workflow")
        for finding in cache_action_findings(
            window,
            action_match.group(1),
            workflow_text,
            restore_ids,
            lines,
            number - 1,
            trusted_workflow_triggers,
        ):
            print(f"{number}: {finding}")
    if re.match(r"(?:-\s*)?uses:\s*msys2/setup-msys2@", stripped, re.I):
        window = step_window(lines, number - 1)
        if not re.search(r"(?m)^\s+cache:\s*(false|0|no|off)\s*$", window, re.I):
            print(f"{number}: msys2/setup-msys2 cache not disabled")
    docker_cache_match = re.match(r"cache-(from|to):\s*(\S.*)$", stripped, re.I)
    if docker_cache_match:
        direction = docker_cache_match.group(1).lower()
        value = docker_cache_match.group(2).strip()
        expected = {
            "from": "${{ inputs.use_build_cache && steps.cache.outputs.source || '' }}",
            "to": (
                "${{ inputs.use_build_cache && env.PUBLISH_IMAGE == 'true' "
                "&& 'type=inline' || '' }}"
            ),
        }[direction]
        if not safe_docker_cache_contract or value != expected:
            print(
                f"{number}: Docker cache-{direction} must use the "
                "digest-pinned validated-image inline-cache contract"
            )
    if re.match(r"(cache-dependency-path|restore-keys|save-always):\s*\S", stripped, re.I):
        print(f"{number}: {stripped}")
    if re.match(r"enableCrossOsArchive:\s*\S", stripped, re.I):
        print(f"{number}: {stripped}")
    match = re.match(r"cache:\s*(\S.*)$", stripped, re.I)
    if match and match.group(1).strip().lower().strip("'\"") not in {"false", "0", "no", "off"}:
        print(f"{number}: {stripped}")
    match = re.match(r"cache-binary:\s*(\S.*)$", stripped, re.I)
    if match and match.group(1).strip().lower().strip("'\"") not in {"false", "0", "no", "off"}:
        print(f"{number}: {stripped}")
    match = re.match(r"no-cache:\s*(\S.*)$", stripped, re.I)
    if match and match.group(1).strip().lower().strip("'\"") == "false":
        print(f"{number}: {stripped}")
PY
  then
    echo "[FAIL] Cache policy scanner failed for $workflow" >&2
    exit 1
  fi
  matches=$(<"$matches_file")
  while IFS= read -r match; do
    [ -n "$match" ] || continue
    echo "[FAIL] Cache policy violation in $workflow: $match" >&2
    workflow_failures=$((workflow_failures + 1))
    failures=$((failures + 1))
  done <<< "$matches"
  if [ "$workflow_failures" -eq 0 ]; then
    echo "[OK] Cache policy: $workflow"
  fi
done

if [ "$failures" -ne 0 ]; then
  exit 1
fi
