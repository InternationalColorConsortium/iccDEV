#!/usr/bin/env python3
# Copyright (c) International Color Consortium.
# SPDX-License-Identifier: BSD-3-Clause
# See LICENSE.md for the complete license text.

"""Check Apply CLI results and generated Cube tables in the coverage artifact."""

import json
import re
import sys
from decimal import Decimal
from pathlib import Path


def require(condition, message):
    if not condition:
        sys.exit(message)


logs = Path(sys.argv[1])
runs = {}
for script in ("RunTests", "hybrid-BuildAndTest"):
    for block in (logs / f"{script}.log").read_text().split("\n+ ")[1:]:
        cmd, _, output = block.partition("\n")
        if cmd.startswith(("iccApplyNamedCmm ", "iccApplySearch ", "iccDumpProfile -v Cube/",
                           "iccDumpProfile -v 100 Cube/")):
            require(cmd not in runs, f"Duplicate command: {cmd}")
            runs[cmd] = output + "\n"


def rows(cmd, channels, count, precision=10, inputs="RGB", text=None):
    """Check right alignment at the actual printed width, including the tab stop."""
    if text is None:
        text = runs[cmd]
    fmt, encoding = text.expandtabs().splitlines()[:2]
    require(fmt.index("; Data Format") == encoding.index("; Encoding"), f"Header alignment: {cmd}")
    _, sep, body = text.rpartition("\n;")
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


def check_layout(output, src, dst, src_encoding="Float", dst_encoding="Float", digits=9):
    width = max(len(src), len(dst))
    expected = [f"Input   {src:<{width}}  icEncode{src_encoding}",
                f"Output  {dst:<{width}}  icEncode{dst_encoding}"]
    lines = output.splitlines()
    require(lines[:2] == expected, f"Expected {expected}, got {lines[:2]}")
    for line in lines[2:]:
        require(line == line.lstrip(), f"Indented report label: {line!r}")
        fields = line.split(maxsplit=2)
        if not fields:
            continue
        if fields[0] == "Side":
            require(line == f"Side    Channel  {'Value':>{digits}}", f"Displaced heading: {line!r}")
        elif fields[0] in ("Input", "Output") and "reflectance:" not in line:
            require(len(fields) == 3, f"Incomplete cell: {line!r}")
            side, label, value = fields
            cell = value if label == "name" else f"{value:>{digits}}"
            require(line == f"{side:<7} {label:<8} {cell}", f"Displaced cell: {line!r}")


def check_table(cmd, results, channels, metadata, dst, *, inputs="RGB", src="'RGB '",
                src_encoding="Float", dst_encoding="Float", width=9):
    """Check layout before splitting rows to compare each channel with its reference."""
    output = runs[cmd]
    check_layout(output, src, dst, src_encoding, dst_encoding, width)
    preamble, sep, samples = output.partition("Sample 1 of ")
    actual_metadata = [line for line in preamble.splitlines()[2:] if line]
    require(actual_metadata == metadata, f"Wrong profile order, labels or requests: {cmd}\n{preamble}")
    expected = []
    for index, (before, after) in enumerate(results, 1):
        expected.append(["Sample", str(index), "of", str(len(results))])
        expected.append(["Side", "Channel", "Value"])
        for side, labels, values in (("Input", inputs, before), ("Output", channels, after)):
            require(len(labels) == len(values), f"Wrong {side} count: {cmd}")
            expected.extend([side, str(c), v] for c, v in zip(labels, values))
    actual = [line.split() for line in (sep + samples).splitlines() if line]
    require(len(actual) == len(expected), f"Wrong table length: {cmd}")
    for line, wanted in zip(actual, expected):
        require(line == wanted, f"{cmd}: expected {wanted!r}, got {line!r}")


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
                check_table(f"iccApplyNamedCmm --table CLUT/nonlinear15.txt 3:10:14 {mode} CLUT/{profile} 0",
                            results, channels, [f"Profile 1  CLUT/{profile}", "Requested intent: perceptual",
                                                request], "'FCLR'", width=14)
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


def cube_rows(name, size):
    lines = (logs / "Cube" / f"generated-{name}.cube").read_text().splitlines()
    header = f"LUT_3D_SIZE {size}"
    require(lines.count(header) == 1, f"{name}: expected {header}")
    table = [line.split() for line in lines[lines.index(header)+1:] if line.strip()]
    require(len(table) == size**3 and all(len(row) == 3 for row in table),
            f"{name}: expected {size**3} RGB triplets")
    return [tuple(map(float, row)) for row in table]


for mode in ("linear", "tetra"):
    for i, actual in enumerate(cube_rows(mode, 5)):
        r, g, b = (i % 5) / 4, (i // 5 % 5) / 4, (i // 25) / 4
        expected = (r*g, g*b, b*r) if mode == "linear" else (min(r, g), min(g, b), min(b, r))
        require(actual == expected, f"{mode} node {i+1}: expected {expected}, got {actual}")
print("- iccApplyToLink matched all 125 pairwise nodes in each interpolation mode.")

cube = logs / "Cube"
domain = (cube / "generated-range.cube").read_text().splitlines()
require("DOMAIN_MIN 0.125 0.125 0.125" in domain and "DOMAIN_MAX 0.25 0.25 0.25" in domain,
        "Precision zero lost the Cube domain")
curves = runs["iccDumpProfile -v 100 Cube/generated-range.icc A2B0"]
require(curves.count("Single Sampled Curve [0.12500000, 0.25000000]") == 3
        and "Profile is valid for version 5.00" in curves, "Incorrect imported range")
for side, tag in (("in", "clrt"), ("out", "clot")):
    dump = runs[f"iccDumpProfile -v Cube/generated-xclr-{side}.icc"]
    require("Profile is valid for version 4.30" in dump and f"'{tag}'" in dump and "'pseq'" in dump,
            f"Invalid xCLR {side} DeviceLink or missing {tag}/pseq")
    dump = runs[f"iccDumpProfile -v Cube/generated-xclr-{side}-v5.icc"]
    require("Profile is valid for version 5.00" in dump and f"'{tag}'" not in dump,
            f"Expected a valid V5 xCLR {side} DeviceLink without a legacy {tag} table")

dump = runs["iccDumpProfile -v Cube/generated-xclr-xyz.icc ALL"]
require("Profile is valid for version 4.30" in dump, "Invalid XYZ-derived V4 DeviceLink")
# D50 Lab after quantizing the fixture to u1.15 XYZ, then to 16-bit PCSLAB.
expected_lab = [
    (0, '"Black"', 0.0, 0.0, 0.0),
    (1, '"Gray"', 51.8380, -0.0039, 0.0039),
    (2, '"Red"', 54.2916, 80.8132, 69.8988),
    (3, '"White"', 100.0, 0.0, 0.0),
]
for tag in ("colorantTableTag", "colorantTableOutTag"):
    block = dump.partition(f"Contents of {tag} tag ")[2].partition("\nContents of ")[0]
    values = block.partition("BEGIN_COLORANTS 4\n# NAME Lab_L Lab_a Lab_b\n")[2]
    actual_lab = [(int(i), name, float(lum), float(a), float(b))
                  for i, name, lum, a, b in (row.split() for row in values.strip().splitlines())]
    require(actual_lab == expected_lab, f"Wrong XYZ to Lab conversion in {tag}: {actual_lab}")
print("- Precision zero preserved [0.125, 0.25] on all three axes. V4 and V5 xCLR links validated.")

require((cube / "argbCalc.icc").read_bytes() == (cube / "argbCalc-json.icc").read_bytes(),
        "aRGB JSON round trip changed the profile")
samples = cube_rows("argbCalc", 17)
require(samples == cube_rows("argbCalc-json", 17), "aRGB Cube tables differ after JSON round trip")
require(all(0 <= v <= 1 for row in samples for v in row), "Invalid aRGB output")
require(samples[1] == (0.537404, 0.0, 0.054743) and samples[16] == (1.0, 0.0, 0.193129),
        "Incorrect aRGB inverse gamma or clipping")
require("Profile is valid for version 5.00" in runs["iccDumpProfile -v Cube/generated-argbCalc.icc"],
        "aRGB Cube import did not validate")
print("- #3231 matched all 4,913 aRGB nodes after the JSON round trip and validated the imported link.")

display = "Display/sRGB_D65_MAT.icc"
lab = rows(f"iccApplyNamedCmm ApplyDataFiles/labValue.txt 3:2:1 0 {display} 1", "RGB", 3, 2, "Lab")
require(lab[0][1] == ["1.00"] * 3 and lab[1][0][-1] == "-12.00", "Incorrect Lab white or signed input")

srgb = "sRGB_v4_ICC_preference.icc"
print("\n#### 16-bit sRGB to Lab (#3225, #3227)\n")
print(f"Relative intent, RGB (32768, 32768, 32768), `{srgb}`.\n")
print("| Interpolation | L | a | b |\n|---|---:|---:|---:|")
for mode, name, expected in ((0, "linear", ["35675", "32896", "32897"]),
                             (1, "tetrahedral", ["35675", "32897", "32896"])):
    cmd = f"iccApplyNamedCmm --table JsonCli/cli-16bit.txt 5:0:0 {mode} {srgb} 1"
    require(cmd in runs, f"Missing 16-bit sRGB run: {cmd}")
    check_table(cmd, [(["32768"] * 3, expected)], "Lab",
                [f"Profile 1  {srgb}", "Requested intent: relative",
                 f"Requested interpolation: {name} ({mode})"], "'Lab '",
                src_encoding="16Bit", dst_encoding="16Bit", width=5)
    print(f"| {name} ({mode}) | {' | '.join(expected)} |")

debug = runs["iccApplyNamedCmm --table -debugcalc JsonCli/cli-16bit.txt 3 0 Calc/argbCalc.icc 1 "
             "PCC/Lab_float-D93_2deg-MAT.icc 3"]
check_layout(debug, "'RGB '", '"nc0003"', "16Bit", digits=10)
require("reflectance:" not in debug and "\nSample 1 of 1\n; Begin Calc Apply\n" in debug and
        "\n; End Calculator Apply\n" in debug and "\nSide    Channel       Value\n" in debug,
        "Incorrect calculator trace or wavelength label on non-spectral data")

args = f"JsonCli/cli-16bit.txt 5:0:0 1 {display} 1 {display} 1"
narrow = f"iccApplySearch {args} -INIT 1"
require(rows(narrow, "RGB", 1, 0) == [(["32768"] * 3, ["32768"] * 3)] and
        "; Initial search: relative, tetrahedral interpolation\n" in runs[narrow], "Incorrect 16-bit search")
require(runs[f"iccApplySearch --table --exportcfganddata JsonCli/generated-search.json {args} --INIT 1"] ==
        runs["iccApplySearch --table --cfg JsonCli/generated-search.json"], "Search replay changed the table")

check_table("iccApplySearch --table --cfg JsonCli/generated-search.json",
            [(["32768"] * 3, ["32768"] * 3)], "RGB",
            [f"Profile 1  {display}", "Requested intent: relative",
             f"Profile 2  {display}", "Requested intent: relative",
             "Requested interpolation: tetrahedral (1) for all profiles",
             "Initial search: relative, tetrahedral interpolation"], "'RGB '",
            src_encoding="16Bit", dst_encoding="16Bit", width=5)

matched = runs["iccApplyNamedCmm --table Named/NamedColorSilverOnly.txt 0 1 "
               "Named/NamedColorSilverOverGray-json.icc 93 Named/NamedColorSilverOverGray.icc 93"]
check_layout(matched, "'nmcl'", "'nmcl'", "Value", "Value")
require("\nInput   name     Silver\nInput   tint        1.0000\nOutput  name     Silver\n" in matched,
        "Silver name or tint changed")

for source, selector, transform, names in (
        ("ApplyDataFiles/labValue.txt", 110, "namedColorimetric", ["Aquamarine", "Magenta", "Yellow"]),
        ("hybrid/Data/cmykGrays.txt", 130, "namedDevice", ["Ocean Deep Blue", "Aquamarine"])):
    table = runs[f"iccApplyNamedCmm --table {source} 0 1 Named/NamedColorV4.icc {selector}"]
    check_layout(table, "'Lab '" if selector == 110 else "'CMYK'", "'nmcl'",
                 "Value" if selector == 110 else "Percent", "Value")
    require(f"\nRequested transform: {transform}\n" in table and
            re.findall(r"^Output +name +(.+)$", table, re.M) == names, f"Incorrect named lookup: {selector}")

silver = runs["iccApplyNamedCmm --table --cfg JsonCli/generated-silver.json"]
require(silver == runs["iccApplyNamedCmm --table --exportcfganddata JsonCli/generated-silver.json "
                       "Named/NamedColorSilverOnly.txt 0 1 Named/NamedColor.icc 1000003"],
        "Over-black replay changed the table")
check_layout(silver, "'nmcl'", '"rs0024"', "Value", "Value")
spectrum = re.findall(r"^Output +(\d+) +(\d+\.\d{4})$", silver, re.M)
require("\nRequested overprint: black\n" in silver and [int(i) for i, _ in spectrum] == list(range(1, 37))
        and spectrum[0][1] == "0.3330", "Incorrect Silver header or spectrum")
wide = runs["iccApplyNamedCmm Named/NamedColorSilverOnly.txt 3:4:1 1 Named/NamedColor.icc 1000003 "
            "PCC/Spec380_1_780-D50_2deg.icc 3"]
_, heading, sample = wide.partition("; Out 1..401\t; In name [tint]\n")
values = sample.partition(";")[0].split()
require(heading and len(values) == 401 and all(re.fullmatch(r"\d+\.\d{4}", v) for v in values)
        and values[:351:10] == [v for _, v in spectrum],
        "Compact Silver heading or shared wavelengths differ at 380–730 nm")

reversed_bands = runs["iccApplyNamedCmm --table Named/NamedColorSilverOnly.txt 3 1 "
                      "Named/NamedColor.icc 1000003 PCC/ReverseBands.icc 3"]
check_layout(reversed_bands, "'nmcl'", '"nc0003"', "Value")
# The PCS is 400, 550, 700 nm. The matrix reverses the device channels.
require("reflectance:" not in reversed_bands and
        re.findall(r"^Output +(\d+) +(\S+)$", reversed_bands, re.M) ==
        [(str(i), spectrum[(nm - 380) // 10][1]) for i, nm in enumerate((700, 550, 400), 1)],
        "Reordered spectral channels mislabeled or incorrect")

args = f"JsonCli/cli-float.txt 3 0 {display} 1 {display} 1 -INIT 1"
check_table(f"iccApplySearch --table {args}", rows(f"iccApplySearch {args}", "RGB", 3, 4), "RGB",
            [f"Profile 1  {display}", "Requested intent: relative",
             f"Profile 2  {display}", "Requested intent: relative",
             "Requested interpolation: linear (0) for all profiles",
             "Initial search: relative, linear interpolation"], "'RGB '")
mixed = "iccApplyNamedCmm -cfg JsonCli/case-055.json"
metadata = []
for index in (1, 2, 3):
    metadata.extend([f"Profile {index}  {display}",
                     "Requested intent: absolute" if index == 2 else "Requested intent: relative",
                     "Requested interpolation: linear (0)" if index == 2 else "Requested interpolation: tetrahedral (1)"])
check_table("iccApplyNamedCmm --table -cfg JsonCli/case-055.json", rows(mixed, "XYZ", 1, 4),
            "XYZ", metadata, "'XYZ '")
rows(f"iccApplyNamedCmm JsonCli/cli-16bit.txt 5 1 {display} 1", "XYZ", 1, 4)
require("; Requested intent: perceptual + black point compensation\n" in
        runs[f"iccApplyNamedCmm JsonCli/cli-float.txt 3 1 {display} 40"], "Missing BPC request")

# The external legacy and JSON files share the first two samples.
reference_rows = rows(f"iccApplyNamedCmm JsonCli/cli-float.txt 3:10 1 {display} 1", "XYZ", 3)
# Full green is the second column in Display/sRGB_D65_MAT.xml. The CLI reference ends in blue.
green = ([0, 1, 0], [0.357601378848728, 0.715202757697456, 0.119200459616243])
for case, expected in (("087", reference_rows[:2] + [green]), ("088", reference_rows[:2])):
    result = json.loads(runs[f"iccApplyNamedCmm -cfg JsonCli/case-{case}.json"])
    profile, = result["appliedProfileSequence"]
    require(profile["iccFile"] == display and profile["intent"] == "relative" and
            profile["interpolation"] == "tetrahedral", f"Wrong profile request in {case}")
    data = result["colorData"]
    require(data["srcSpace"] == "RGB " and data["space"] == "XYZ " and
            data["srcEncoding"] == data["encoding"] == "float" and len(data["data"]) == len(expected),
            f"Wrong spaces, encodings or sample count in {case}")
    for sample, (src, dst) in zip(data["data"], expected):
        require(sample["sv"] == list(map(float, src)) and len(sample["v"]) == 3 and
                all(abs(v - float(d)) < 1e-7 for v, d in zip(sample["v"], dst)),
                f"Incorrect external sample in {case}: {sample}")


def hybrid_rows(name, inputs, channels):
    """Compare the exported inputs with the original CLI rows at the printed precision."""
    results = rows(name, channels, 2, 4, inputs, (logs / f"{name}.txt").read_text())
    data = json.loads((logs / f"{name}.json").read_text())["colorData"]
    require([[f"{v:.4f}" for v in sample["v"]] for sample in data["data"]] == [r[0] for r in results],
            f"Exported {name} samples differ from text")
    return results


def hybrid_metadata(side, profiles):
    metadata = [f"{side} reflectance: channels 1-36, 380-730 nm, 10 nm step"]
    for i, profile in enumerate(profiles, 1):
        metadata.extend([f"Profile {i}  ICC/{profile}.icc", "Requested intent: absolute"])
    metadata.append("Requested interpolation: tetrahedral (1) for all profiles")
    return metadata


bands = range(1, 37)
cmyk, spec = "CMYK_Hybrid_Profile", "Spec380_10_730-D50_2deg"
forward = hybrid_rows("cmykGraysRef", "CMYK", bands)
reverse = hybrid_rows("cmykGraysEst", bands, "CMYK")
check_table("iccApplyNamedCmm --table --cfg config/cmykGraysRef.json", forward, bands,
            hybrid_metadata("Output", [cmyk, spec]), '"nc0024"',
            inputs="CMYK", src="'CMYK'", src_encoding="Percent")
check_table("iccApplySearch --table --cfg config/cmykGraysEst.json", reverse, "CMYK",
            hybrid_metadata("Input", [spec, "Lab_float-D50_2deg", cmyk]) +
            ["Initial search: absolute, tetrahedral interpolation"], "'CMYK'",
            inputs=bands, src='"nc0024"', dst_encoding="Value")
require([dst for _, dst in forward] == [src for src, _ in reverse], "Hybrid reflectance samples changed")
# The forward input is percent. The reverse output is a fraction.
delta = max(abs(Decimal(pct) - 100 * Decimal(value))
            for (source, _), (_, result) in zip(forward, reverse) for pct, value in zip(source, result))
require(delta <= Decimal("0.01"), f"CMYK round-trip error of {delta} percentage points")

print("\n#### Apply output (#3227)\n")
print("Checked table columns, mixed profiles, Search replay, signed Lab, "
      "named colors, calculator output, reversed bands and all external samples.")
print(f"All 72 hybrid reflectances and 36 shared Silver wavelengths matched at four decimals. "
      f"Maximum CMYK round-trip error was {delta:.4f} percentage points.")
