#!/usr/bin/env python3
# Copyright (c) International Color Consortium.
# SPDX-License-Identifier: BSD-3-Clause
# See LICENSE.md for the complete license text.

"""Check #3225 and #3227 against traced CLI output in the coverage artifact."""

import json
import re
import sys
from pathlib import Path


def require(condition, message):
    if not condition:
        sys.exit(message)


logs = Path(sys.argv[1])
runs = {}
for block in (logs / "RunTests.log").read_text().split("\n+ ")[1:]:
    cmd, _, output = block.partition("\n")
    if cmd.startswith(("iccApplyNamedCmm ", "iccApplySearch ")):
        require(cmd not in runs, f"Duplicate command: {cmd}")
        runs[cmd] = output + "\n"


def rows(cmd, channels, count, precision=10, inputs="RGB"):
    """Check right alignment at the actual printed width, including the tab stop."""
    fmt, encoding = runs[cmd].expandtabs().splitlines()[:2]
    require(fmt.index("; Data Format") == encoding.index("; Encoding"), f"Header alignment: {cmd}")
    _, sep, body = runs[cmd].rpartition("\n;")
    heading, *lines = (sep.lstrip("\n") + body).expandtabs().splitlines()
    labels = " ".join(f"Out {c}" for c in channels)
    sources = " ".join(f"In {c}" for c in inputs)
    require(" ".join(heading.split()) == f"; {labels} ; {sources}", f"Bad heading: {cmd}")
    ends = [m.end() for m in re.finditer(r"(?:Out|In) \w+", heading)]
    require(len(lines) == count, f"Expected {count} samples: {cmd}")
    results = []
    for line in lines:
        dst, src = line.split(";")
        fields = re.finditer(rf"[+-]?\d+\.\d{{{precision}}}\b" if precision else r"[+-]?\d+\b", line)
        require([m.end() for m in fields] == ends and len(dst.split()) == len(channels)
                and len(src.split()) == len(inputs), f"Precision or alignment: {cmd}\n{line}")
        results.append((src.split(), dst.split()))
    return results


def check_table(cmd, results, channels, metadata):
    tool, args = cmd.split(" ", 1)
    output = runs[f"{tool} --table {args}"]
    preamble, sep, samples = output.partition("Sample 1 of ")
    actual_metadata = [line for line in preamble.splitlines() if line.strip()][2:]
    require(actual_metadata == metadata, f"Wrong profile order, labels or requests: {cmd}\n{preamble}")
    expected = []
    for index, (src, dst) in enumerate(results, 1):
        expected.append(["Sample", str(index), "of", str(len(results))])
        expected.append(["Side", "Channel", "Value"])
        expected.extend(["Input", c, v] for c, v in zip("RGB", src))
        expected.extend(["Output", str(c), v] for c, v in zip(channels, dst))
    actual = [line.split() for line in (sep + samples).splitlines() if line.strip()]
    require(actual == expected, f"Table differs from text: {cmd}")


def read_rgb(name):
    return [tuple(map(float, line.split())) for line in
            (logs / "CLUT" / name).read_text().splitlines()[2:] if line.strip()]


points = read_rgb("nonlinear15.txt")
require(all(len(p) == len(set(p)) == 3 and all(0 < x < 1 for x in p) for p in points),
        "Expected three distinct interior coordinates per row")
orders = ["".join(sorted("RGB", key=dict(zip("RGB", p)).get)) for p in points]
require(len(points) == len(set(orders)) == 6, "Expected all six strict RGB orderings")
edges = read_rgb("rgbFloat.txt")
corners = {p for p in edges if len(p) == 3 and all(v in (0, 1) for v in p)}
require(len(corners) == 8 and (0.5, 0.5, 0.5) in edges, "Missing corners or mid-gray tie")

channels = range(1, 16)
with (logs / "nonlinear15.tsv").open("w") as report:
    print("profile\tmode\torder\tR\tG\tB\texpected\tactual", file=report)
    for mode, name in enumerate(("linear", "tetrahedral")):
        request = f"Requested interpolation: {name} ({mode})"
        max_error = 0.0
        for profile in ("nonlinear15.icc", "nonlinear15-json.icc"):
            cmd = f"iccApplyNamedCmm CLUT/nonlinear15.txt 3:10:14 {mode} CLUT/{profile} 0"
            require(f"; CLUT/{profile}\n; Requested intent: perceptual\n; {request}\n" in runs[cmd],
                    f"Wrong profile, intent or interpolation: {cmd}")
            results = rows(cmd, channels, len(points))
            for rgb, order, (src, dst) in zip(points, orders, results):
                r, g, b = rgb
                expected = min(rgb) if mode else r*g*b
                require(tuple(map(float, src)) == rgb and float(dst[0]) == expected,
                        f"{cmd} {order}: expected {expected} for {rgb}, got {src} -> {dst}")
                for i, value in enumerate(dst[1:], 1):
                    error = abs(float(value) - (0.32*r + 0.16*g + 0.08*b + 0.01*i))
                    require(error < 1e-7, f"{cmd} {order}: channel {i+1} error {error}")
                    max_error = max(max_error, error)
                print(profile, mode, order, *rgb, f"{expected:.10f}", dst[0], sep="\t", file=report)
            if profile == "nonlinear15.icc":
                reference = runs[cmd]
            else:
                require(reference == runs[cmd].replace(profile, "nonlinear15.icc"),
                        f"XML and JSON differ in {name} mode")
            if profile == ("nonlinear15.icc" if mode else "nonlinear15-json.icc"):
                check_table(cmd, results, channels, [f"Profile 1  CLUT/{profile}",
                            "Requested intent: perceptual", request])
        (logs / f"CLUT/mode-{mode}.log").write_text(reference)
        print(f"- {name.capitalize()} maximum absolute error on channels 2–15 was {max_error:.3g}.")

        # The three pair minima distinguish swaps of the two larger axes.
        for source, samples in [("CLUT/nonlinear15.txt", points), ("ApplyDataFiles/rgbFloat.txt", edges)]:
            cmd = f"iccApplyNamedCmm {source} 3:10:14 {mode} CLUT/generated-pairwise.icc 0"
            require(f"; {request}\n" in runs[cmd], f"Wrong interpolation: {cmd}")
            for rgb, (src, dst) in zip(samples, rows(cmd, "RGB", len(samples))):
                r, g, b = rgb
                expected = (min(r, g), min(g, b), min(b, r)) if mode else (r*g, g*b, b*r)
                require(tuple(map(float, src)) == rgb and tuple(map(float, dst)) == expected,
                        f"{cmd}: expected {expected} for {rgb}, got {src} -> {dst}")

print(f"- All {6*(len(points)+len(edges))} pairwise results matched exactly across both modes.")
display = "Display/sRGB_D65_MAT.icc"
lab = rows(f"iccApplyNamedCmm ApplyDataFiles/labValue.txt 3:2:1 0 {display} 1", "RGB", 3, 2, "Lab")
require(lab[0][1] == ["1.00"] * 3 and lab[1][0][-1] == "-12.00", "Incorrect Lab white or signed input")
args = f"JsonCli/cli-16bit.txt 5:0:0 1 {display} 1 {display} 1"
narrow = f"iccApplySearch {args} -INIT 1"
require(rows(narrow, "RGB", 1, 0) == [(["32768"] * 3, ["32768"] * 3)] and
        "; Initial search: relative, tetrahedral interpolation\n" in runs[narrow], "Incorrect 16-bit search")
require(runs[f"iccApplySearch --table --exportcfganddata JsonCli/generated-search.json {args} --INIT 1"] ==
        runs["iccApplySearch --table --cfg JsonCli/generated-search.json"], "Search replay changed the table")

for source, selector, transform, names in (
        ("ApplyDataFiles/labValue.txt", 110, "namedColorimetric", ["Aquamarine", "Magenta", "Yellow"]),
        ("hybrid/Data/cmykGrays.txt", 130, "namedDevice", ["Ocean Deep Blue", "Aquamarine"])):
    table = runs[f"iccApplyNamedCmm --table {source} 0 1 Named/NamedColorV4.icc {selector}"]
    require(f"\nRequested transform: {transform}\n" in table and
            re.findall(r"^Output +name +(.+)$", table, re.M) == names, f"Incorrect named lookup: {selector}")

silver = runs["iccApplyNamedCmm --table --cfg JsonCli/generated-silver.json"]
require(silver == runs["iccApplyNamedCmm --table --exportcfganddata JsonCli/generated-silver.json "
                       "Named/NamedColorSilverOnly.txt 0 1 Named/NamedColor.icc 1000003"],
        "Over-black replay changed the table")
src, dst = silver.splitlines()[:2]
require(src.index("icEncodeValue") == dst.index("icEncodeValue") and "\nRequested overprint: black\n" in silver
        and len(re.findall(r"^Output +\d+ +", silver, re.M)) == 36
        and re.search(r"^Output +1 +0\.3330$", silver, re.M), "Incorrect Silver header or spectrum")

search = f"iccApplySearch JsonCli/cli-float.txt 3 0 {display} 1 {display} 1 -INIT 1"
check_table(search, rows(search, "RGB", 3, 4), "RGB",
            [f"Profile 1  {display}", "Requested intent: relative",
             f"Profile 2  {display}", "Requested intent: relative",
             "Requested interpolation: linear (0) for all profiles",
             "Initial search: relative, linear interpolation"])
mixed = "iccApplyNamedCmm -cfg JsonCli/case-055.json"
metadata = []
for index in (1, 2, 3):
    metadata.extend([f"Profile {index}  {display}",
                     "Requested intent: absolute" if index == 2 else "Requested intent: relative",
                     "Requested interpolation: linear (0)" if index == 2 else "Requested interpolation: tetrahedral (1)"])
check_table(mixed, rows(mixed, "XYZ", 1, 4), "XYZ", metadata)
rows(f"iccApplyNamedCmm JsonCli/cli-16bit.txt 5 1 {display} 1", "XYZ", 1, 4)
require("; Requested intent: perceptual + black point compensation\n" in
        runs[f"iccApplyNamedCmm JsonCli/cli-float.txt 3 1 {display} 40"], "Missing BPC request")

# The external legacy and JSON files share the first two samples.
reference_rows = rows(f"iccApplyNamedCmm JsonCli/cli-float.txt 3:10 1 {display} 1", "XYZ", 3)
for case, count in (("087", 3), ("088", 2)):
    result = json.loads(runs[f"iccApplyNamedCmm -cfg JsonCli/case-{case}.json"])
    profile, = result["appliedProfileSequence"]
    require(profile["iccFile"] == display and profile["intent"] == "relative" and
            profile["interpolation"] == "tetrahedral", f"Wrong profile request in {case}")
    data = result["colorData"]
    require(data["srcSpace"] == "RGB " and data["space"] == "XYZ " and len(data["data"]) == count,
            f"Wrong spaces or sample count in {case}")
    for sample, (src, dst) in zip(data["data"][:2], reference_rows):
        require(sample["sv"] == list(map(float, src)) and len(sample["v"]) == 3 and
                all(abs(v - float(d)) < 1e-7 for v, d in zip(sample["v"], dst)),
                f"External samples differ from text in {case}: {sample}")

print("\n#### Apply output (#3227)\n")
print("CLUT, mixed-profile and Search tables matched the text values. Checked 16-bit alignment, "
      "signed Lab, named lookups, Silver over black, Search replay and external JSON and legacy samples.")
