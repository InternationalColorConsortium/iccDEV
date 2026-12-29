#!/usr/bin/env python3
# Copyright (c) International Color Consortium.
# SPDX-License-Identifier: BSD-3-Clause
# See LICENSE.md for the complete license text.

"""Paired A/B comparison of two iccBenchApply builds.

Runs the same CLUT, matrix and v4 LUT cases against a base build and a head
build. Rounds interleave the builds and alternate which one goes first to
reduce ordering effects. Each (case, threads) pair reports the median Mpx/s
of each build, the median per-round head/base ratio, the number of rounds
the head won, and an unadjusted two-sided sign-test p-value excluding ties.

Output checksums are hashes of the raw float results, so they must be equal:
a difference fails the run. Timing is report-only because shared runners vary
too much to gate on a single measurement.
"""

from __future__ import annotations

import argparse
import math
import re
import statistics
import subprocess
import sys
from pathlib import Path

CASES = (
    # name, interpolation, chain of (profile, intent). A profile is relative to
    # the source root; an "xml:" profile is built from that XML with iccFromXml.
    ("clut8", 0, (("xml:Testing/CLUT/avx2-3d-8-output.xml", 0),)),
    ("clut9", 0, (("xml:Testing/CLUT/avx2-3d-9-output.xml", 0),)),
    ("clut15", 0, (("xml:Testing/CLUT/avx2-3d-15-output.xml", 0),)),
    ("mat", 0, (("Testing/ApplyDataFiles/test-profiles/sRGB_D65_MAT.icc", 1),)),
    ("v4lut-lin", 0, (("Testing/sRGB_v4_ICC_preference.icc", 0),)),
    ("v4lut-tet", 1, (("Testing/sRGB_v4_ICC_preference.icc", 0),)),
    # The CMYK B2A is a three-input, four-output LUT.
    ("rgb-cmyk", 0, (("Testing/sRGB_v4_ICC_preference.icc", 0),
                     ("xml:Testing/V2/v2CmykLut16.xml", 0))),
)
LABEL_RE = re.compile(r"[A-Za-z0-9._-]+")
CSV_HEADER = "case,threads,mpx_per_sec,min,max,checksum,status"
HEX_RE = re.compile(r"0x[0-9a-fA-F]{8}")
RUN_TIMEOUT_SECONDS = 600
SIGNIFICANT_P = 0.05
MATERIAL_RATIO = 0.05


def tool(tree: Path, directory: str, name: str) -> Path:
    path = tree / "Tools" / directory / name
    if not path.is_file():
        raise SystemExit(f"Missing tool: {path}")
    return path


def make_profiles(source: Path, from_xml: Path, work: Path) -> dict[str, Path]:
    profiles: dict[str, Path] = {}
    for _, _, chain in CASES:
        for spec, _ in chain:
            if spec in profiles:
                continue
            if not spec.startswith("xml:"):
                profiles[spec] = source / spec
                continue
            xml = source / spec[len("xml:"):]
            target = work / f"{xml.stem}.icc"
            result = subprocess.run(
                [str(from_xml), str(xml), str(target)],
                capture_output=True, text=True, timeout=RUN_TIMEOUT_SECONDS, check=False,
            )
            if result.returncode != 0 or not target.is_file():
                raise SystemExit(f"iccFromXml failed for {xml} (exit {result.returncode})\n"
                                 f"{result.stdout}{result.stderr}")
            profiles[spec] = target
    return profiles


def run_case(bench: Path, args: argparse.Namespace, interp: int,
             chain: list[tuple[Path, int]]) -> list[tuple[str, float, str]]:
    command = [
        str(bench), "-csv", "-pixels", str(args.pixels), "-repeats", str(args.repeats),
        "-threads", ",".join(args.threads), str(interp),
    ]
    for profile, intent in chain:
        command += [str(profile), str(intent)]
    result = subprocess.run(
        command, capture_output=True, text=True, timeout=RUN_TIMEOUT_SECONDS, check=False,
    )
    lines = result.stdout.splitlines()
    if result.returncode != 0 or not lines or lines[0] != CSV_HEADER:
        raise SystemExit(f"iccBenchApply failed (exit {result.returncode}): {bench}\n"
                         f"{result.stdout}{result.stderr}")
    pending = set(args.threads)
    rows: list[tuple[str, float, str]] = []
    for line in lines[1:]:
        fields = line.split(",")
        if (len(fields) != 7 or fields[0] != "chain" or fields[1] not in pending
                or not HEX_RE.fullmatch(fields[5]) or fields[6] != "ok"):
            raise SystemExit(f"Invalid or unexpected row from {bench}: {line}")
        try:
            median, low, high = map(float, fields[2:5])
        except ValueError:
            raise SystemExit(f"Invalid throughput from {bench}: {line}") from None
        if not 0 < low <= median <= high < math.inf:
            raise SystemExit(f"Invalid throughput from {bench}: {line}")
        pending.remove(fields[1])
        rows.append((fields[1], median, fields[5].lower()))
    if pending:
        raise SystemExit(f"Missing thread counts from {bench}: {', '.join(sorted(pending))}")
    return rows


def sign_test_p(wins: int, rounds: int) -> float:
    tail = min(wins, rounds - wins)
    total = sum(math.comb(rounds, i) for i in range(tail + 1))
    return min(1.0, 2 * total / 2 ** rounds)


def verdict(ratio: float, p_value: float) -> str:
    if abs(ratio - 1) < MATERIAL_RATIO:
        return "under 5%"
    if p_value >= SIGNIFICANT_P:
        return "inconclusive"
    return "faster" if ratio > 1 else "slower"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--base", type=Path, required=True, help="base build tree")
    parser.add_argument("--head", type=Path, required=True, help="head build tree")
    parser.add_argument("--source", type=Path, required=True,
                        help="source tree holding the Testing fixtures")
    parser.add_argument("--work", type=Path, required=True, help="empty scratch directory")
    parser.add_argument("--label", required=True, help="build variant name for the report")
    parser.add_argument("--report", type=Path, required=True, help="Markdown report to append")
    parser.add_argument("--csv", type=Path, required=True, help="raw per-round results")
    parser.add_argument("--rounds", type=int, default=7)
    parser.add_argument("--threads", default="1,4")
    parser.add_argument("--pixels", type=int, default=1048576)
    parser.add_argument("--repeats", type=int, default=5)
    args = parser.parse_args()

    if not LABEL_RE.fullmatch(args.label):
        raise SystemExit("--label may contain only letters, digits, '.', '_' and '-'")
    if not 6 <= args.rounds <= 99 or args.pixels < 1 or args.repeats < 1:
        raise SystemExit("Use --rounds 6-99 (fewer cannot reach p < 0.05), --pixels >= 1 and --repeats >= 1")
    if not re.fullmatch(r"[0-9]+(,[0-9]+)*", args.threads):
        raise SystemExit("--threads must be a comma-separated list of counts")
    args.threads = [count.lstrip("0") for count in args.threads.split(",")]
    if "" in args.threads or len(set(args.threads)) != len(args.threads):
        raise SystemExit("--threads must contain distinct positive counts")

    args.work.mkdir(parents=True, exist_ok=True)
    source = args.source.resolve()
    trees = {"base": args.base.resolve(), "head": args.head.resolve()}
    bench = {key: tool(tree, "IccBenchApply", "iccBenchApply") for key, tree in trees.items()}
    profiles = make_profiles(source, tool(trees["head"], "IccFromXml", "iccFromXml"), args.work)

    results: dict[tuple[str, str, str], list[float]] = {}
    checksums: dict[tuple[str, str], set[str]] = {}
    lines = ["round,tree,case,threads,median_mpx,checksum"]
    for round_number in range(1, args.rounds + 1):
        order = ("base", "head") if round_number % 2 else ("head", "base")
        for key in order:
            for name, interp, chain in CASES:
                resolved = [(profiles[spec], intent) for spec, intent in chain]
                for threads, mpx, checksum in run_case(bench[key], args, interp, resolved):
                    results.setdefault((key, name, threads), []).append(mpx)
                    checksums.setdefault((name, threads), set()).add(checksum)
                    lines.append(f"{round_number},{key},{name},{threads},{mpx:.3f},{checksum}")
    args.csv.write_text("\n".join(lines) + "\n", encoding="ascii")

    mismatches = [key for key, values in checksums.items() if len(values) != 1]
    out = [f"#### {args.label}", ""]
    if mismatches:
        out.append("Output checksums differ for: "
                   + ", ".join(f"{name}/{threads}" for name, threads in mismatches) + ".")
    else:
        out.append("Output checksums are identical for every case.")
    out += ["", f"{args.rounds} interleaved rounds, alternating order; "
            f"{args.repeats} timed repeats per case, {args.pixels} pixels, "
            f"threads {','.join(args.threads)}.",
            "Two-sided sign-test p values exclude ties and are unadjusted for multiple "
            "comparisons. Timing is report-only.", "",
            "| Case | Threads | Base Mpx/s | Head Mpx/s | Median paired ratio | Wins/non-ties | Unadjusted p | Verdict |",
            "|---|---:|---:|---:|---:|---:|---:|---|"]
    for name, _, _ in CASES:
        for threads in args.threads:
            base = results["base", name, threads]
            head = results["head", name, threads]
            ratios = [h / b for h, b in zip(head, base)]
            wins = sum(1 for ratio in ratios if ratio > 1)
            trials = sum(1 for ratio in ratios if ratio != 1)
            ratio = statistics.median(ratios)
            p_value = sign_test_p(wins, trials)
            out.append(
                f"| {name} | {threads} | {statistics.median(base):.1f} "
                f"| {statistics.median(head):.1f} | {ratio:.2f} "
                f"| {wins}/{trials} | {p_value:.3f} | {verdict(ratio, p_value)} |")
    out.append("")
    with args.report.open("a", encoding="ascii") as report:
        report.write("\n".join(out) + "\n")
    print("\n".join(out))
    return 1 if mismatches else 0


if __name__ == "__main__":
    sys.exit(main())
