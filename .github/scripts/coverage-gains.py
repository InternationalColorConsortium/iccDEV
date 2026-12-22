#!/usr/bin/env python3
# Copyright (c) International Color Consortium.
# SPDX-License-Identifier: BSD-3-Clause
# See LICENSE.md for the complete license text.

"""Attribute new lines to successive CLI groups on the same instrumented build."""

import csv
import json
import subprocess
import tempfile
from collections import defaultdict
from pathlib import Path


report = Path("coverage-report")
combined = report / "combined"
offline = ["baseline", "formats", "apply", "plots", "carriers", "faults"]
groups = offline.copy()
registry = report / "registry"
registry_map = registry / "profile-binary-ids.tsv"
evidence = registry / "coverage"
if registry_map.is_file():
    groups.append("registry")
    evidence.mkdir(exist_ok=True)


def run(*args):
    result = subprocess.run(args, capture_output=True)
    if result.returncode or result.stderr:
        raise SystemExit(f"{args[0]} exited {result.returncode}: {result.stderr.decode()}")
    return result.stdout


def measure(binary, source, inputs, output=None):
    with tempfile.TemporaryDirectory() as tmp:
        paths = Path(tmp) / "inputs.txt"
        paths.write_text("".join(f"{path}\n" for path in sorted(inputs)))
        data = Path(tmp) / "merged.profdata"
        run("llvm-profdata-22", "merge", "-sparse", f"--input-files={paths}", "-o", data)
        export = run("llvm-cov-22", "export", binary, f"-instr-profile={data}",
                     "-summary-only", source)
        if output:
            output.write_bytes(export)
        return json.loads(export)["data"][0]["totals"]


def aggregate(objects):
    result = {}
    for metric in ("lines", "regions", "functions", "branches"):
        covered = sum(obj[metric]["covered"] for obj in objects)
        count = sum(obj[metric]["count"] for obj in objects)
        result[metric] = {"covered": covered, "count": count,
                          "percent": 100 * covered / count if count else None}
    return result


def rows(path):
    with path.open() as f:
        yield from csv.reader(f, delimiter="\t")


profiles = defaultdict(lambda: defaultdict(list))
for build_id, path in rows(combined / "profile-binary-ids.tsv"):
    raw = Path(path)
    prefix = raw.name.split("-", 1)[0]
    group = "baseline" if raw.parent.name != "scripts" or prefix.isdecimal() else prefix
    profiles[build_id][group].append(path)
if registry_map.is_file():
    for build_id, path in rows(registry_map):
        profiles[build_id]["registry"].append(path)

seen = {group for mapping in profiles.values() for group in mapping}
if seen != set(groups):
    raise SystemExit(f"Missing or unexpected profile groups: {seen ^ set(groups)}")

objects = {}
totals = [0, 0]
gains = {group: [0, 0] for group in groups}
with (combined / "line-gains.tsv").open("w") as f:
    table = csv.writer(f, delimiter="\t", lineterminator="\n")
    table.writerow(["object", "total", *groups])
    for name, build_id, binary, source in rows(combined / "objects.tsv"):
        tool = name.startswith("icc")
        directory = combined / "tools" if tool else combined
        summary = json.loads((directory / f"{name}-summary.json").read_text())
        objects[name] = summary["data"][0]["totals"]
        expected = objects[name]["lines"]
        totals[int(tool)] += expected["count"]
        by_group = profiles.pop(build_id)
        inputs = []
        previous = 0
        increments = []
        for group in groups:
            current = previous
            if group in by_group:
                inputs.extend(by_group.pop(group))
                output = evidence / f"{name}-summary.json" if group == "registry" else None
                result = measure(binary, source, inputs, output)
                if output:
                    objects[name] = result
                current = result["lines"]["covered"]
                if result["lines"]["count"] != expected["count"] or current < previous:
                    raise SystemExit(f"Inconsistent line counts for {name} at {group}")
            if group == offline[-1] and current != expected["covered"]:
                raise SystemExit(f"Combined line count mismatch for {name}")
            gains[group][int(tool)] += current - previous
            increments.append(current - previous)
            previous = current
        if by_group:
            raise SystemExit(f"Unexpected profile group for {name}: {list(by_group)}")
        table.writerow([name, expected["count"], *increments])
if profiles:
    raise SystemExit(f"Unmatched ELF build IDs: {list(profiles)}")

libraries = [obj for name, obj in objects.items() if not name.startswith("icc")]
tools = [obj for name, obj in objects.items() if name.startswith("icc")]
if registry_map.is_file():
    inclusive = {"objects": objects, "libraries": aggregate(libraries), "tools": aggregate(tools)}
    (evidence / "totals.json").write_text(json.dumps(inclusive, indent=2) + "\n")

with (combined / "line-gains.md").open("w") as f:
    print("### Lines first covered in each group\n", file=f)
    print("Baseline includes the direct tests and nine standard scripts. "
          f"Coverage accumulates in row order across {len(libraries)} libraries and {len(tools)} CLI executables. "
          "Shared source counts once per executable. Registry gains are separate from combined coverage.\n", file=f)
    print("| Group | New library lines | Library covered/total | New CLI lines | CLI covered/total |\n"
          "|---|---:|---:|---:|---:|", file=f)
    lib_lines = cli_lines = 0
    for group, (library, cli) in gains.items():
        lib_lines += library
        cli_lines += cli
        print(f"| {group} | {library} | {lib_lines}/{totals[0]} ({lib_lines / totals[0]:.2%}) | "
              f"{cli} | {cli_lines}/{totals[1]} ({cli_lines / totals[1]:.2%}) |", file=f)
    print(file=f)
