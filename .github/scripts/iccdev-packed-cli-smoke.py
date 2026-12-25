#!/usr/bin/env python3
# Copyright (c) 2026 The International Color Consortium. All rights reserved.
# SPDX-License-Identifier: BSD-3-Clause

"""Compare packed TIFFs and optional DeviceLink grids with the ordinary CMM."""

import argparse
import json
from pathlib import Path
import re
import struct
import subprocess
import tempfile


TESTING = Path(__file__).resolve().parents[2] / "Testing"
SETTINGS = ("1", "0", "0", "0", "0", "eight.icc", "0")
# Only known device discovery failures qualify for a skip. Driver, kernel,
# profile, I/O and conversion errors must fail even on an optional GPU lane.
NO_GPU = re.compile(
    r"GPU setup failed: (?:"
    r"No CUDA GPU with compute capability [0-9]+\.[0-9] or later|"
    r"(?:cuInit|cuDeviceGetCount): .+ \(100\)|"
    r"Cannot load libcuda\.so\.1: libcuda\.so\.1: cannot open shared object file: No such file or directory|"
    r"No OpenCL GPU found|No OpenCL GPU with correctly rounded FP32 division|"
    r"clGetPlatformIDs returned OpenCL error -1001|"
    r"System OpenCL\.dll unavailable \(Windows error 126\)|System OpenCL framework unavailable)"
)


def pixels(path, size, rows=None):
    """Read uncompressed 8CLR TIFFs, allowing different strip layouts."""
    data = path.read_bytes()
    order = {b"II": "<", b"MM": ">"}[data[:2]]
    magic, offset = struct.unpack_from(order + "HI", data, 2)
    if magic != 42:
        raise ValueError(f"{path.name}: expected a classic TIFF")
    fields = {}
    count, = struct.unpack_from(order + "H", data, offset)
    for i in range(count):
        entry = offset + 2 + 12 * i
        tag, kind, n, value = struct.unpack_from(order + "HHII", data, entry)
        if kind in (3, 4):
            fmt = order + str(n) + ("H" if kind == 3 else "I")
            fields[tag] = struct.unpack_from(fmt, data, entry + 8 if struct.calcsize(fmt) <= 4 else value)
    expected = {
        256: (size,), 257: (size,), 258: (8,) * 8, 259: (1,), 262: (1,),
        277: (8,), 284: (1,), 338: (0,) * 7,
    }
    if rows:
        expected[278] = (rows,)
    for tag, values in expected.items():
        if fields.get(tag) != values:
            raise ValueError(f"{path.name}: TIFF tag {tag} expected {values}, got {fields.get(tag)}")
    rows, = fields[278]
    lengths = tuple(min(rows, size - y) * size * 8 for y in range(0, size, rows))
    if fields[279] != lengths or len(fields[273]) != len(lengths):
        raise ValueError(f"{path.name}: invalid strip counts")
    raster = b"".join(data[start:start + n] for start, n in zip(fields[273], lengths))
    if len(raster) != size * size * 8:
        raise ValueError(f"{path.name}: incomplete raster")
    return raster


def grid_table(link, work, name, *options):
    # Ignore the profile timestamp and ID. Compare all 4,913 nodes, including
    # interior samples where a rounded float span can change the result.
    subprocess.run([link, *options, name, "0", "17", "1", "Eight", "0.1", "0.9",
                    "1", "0", "eight.icc", "1"], cwd=work, check=True)
    data = (work / name).read_bytes()
    count, = struct.unpack_from(">I", data, 128)
    for i in range(count):
        tag, offset, size = struct.unpack_from(">4sII", data, 132 + 12 * i)
        if tag == b"A2B0" and size >= 17**3 * 8 * 4 and offset + size <= len(data):
            return data[offset:offset + size]
    raise ValueError(f"{name}: missing or incomplete A2B0 table")


def smoke(args, work):
    apply = args.apply.resolve(strict=True)
    subprocess.run([args.from_xml.resolve(strict=True), TESTING / "CLUT/avx2-3d-8-output.xml",
                    "eight.icc"], cwd=work, check=True)
    source = TESTING / "JsonCli/rgb-4x4-8bit.tif"
    subprocess.run([apply, "--quiet", "--threads", "1", source, "reference-4.tif", *SETTINGS],
                   cwd=work, check=True)
    subprocess.run([apply, "--quiet", "--cpu-packed", "--dst-strip-rows", "3",
                    "--exportcfg", "strips.json", source, "strips.tif", *SETTINGS],
                   cwd=work, check=True)
    (work / "strips.tif").unlink()
    subprocess.run([apply, "--quiet", "--cfg", "strips.json"], cwd=work, check=True)
    if pixels(work / "strips.tif", 4, rows=3) != pixels(work / "reference-4.tif", 4):
        raise ValueError("Config replay changed the 8CLR samples")

    # Convert RGB16 and planar RGB8 to contiguous RGB8. Both rasters dispatch
    # four worker spans, and the second grows the reusable GPU buffers.
    srgb = TESTING / "sRGB_v4_ICC_preference.icc"
    reference = {}
    for size, fixture in ((64, "hybrid/Data/art1-small.tiff"), (1024, "mcs/prev.tif")):
        source = work / f"rgb-{size}.tif"
        subprocess.run([apply, "--quiet", "--threads", "1", TESTING / fixture, source,
                        "1", "0", "0", "0", "0", srgb, "1", srgb, "1"], cwd=work, check=True)
        output = f"reference-{size}.tif"
        subprocess.run([apply, "--quiet", "--threads", "1", source, output, *SETTINGS],
                       cwd=work, check=True)
        reference[size] = pixels(work / output, size)
        source.rename(work / f"café {size}.tif")

    if args.link:
        link = args.link.resolve(strict=True)
        ordinary = grid_table(link, work, "ordinary.icc")

    for mode in ("cpu", "gpu"):
        pairs = [[f"café {n}.tif", f"{mode} 結果 {n}.tif"] for n in reference]
        (work / "pairs.json").write_text(json.dumps(pairs, ensure_ascii=False), encoding="utf-8")
        workers = ["--threads", "4"] if mode == "cpu" else []
        command = [apply, "--quiet", f"--{mode}-packed", *workers, "--dst-strip-rows", "3",
                   "--batch-list", "pairs.json", *SETTINGS]
        result = subprocess.run(command, cwd=work, stderr=subprocess.PIPE,
                                encoding="utf-8", errors="replace")
        stderr = result.stderr.strip()
        if (mode == "gpu" and not args.require_gpu and result.returncode == 1
                and NO_GPU.fullmatch(stderr) and not any((work / dst).exists() for _, dst in pairs)):
            print(f"SKIP packed GPU: {stderr}")
            print("::notice::Packed CPU parity passed. No compatible GPU was available for device parity.")
            continue
        print(stderr)
        result.check_returncode()
        markers = ["packed-gpu images=2 contexts=1 programs=1 table_uploads=1"]
        if mode == "cpu":
            markers = ["packed-cpu images=2 threads=4", "packed-cpu-all-workers images=2"]
            if args.require_fused:
                markers.append("packed-cpu-fused images=2")
        for marker in markers:
            if marker not in stderr.splitlines():
                raise RuntimeError(f"Missing execution counter: {marker}")
        for size, (_, dst) in zip(reference, pairs):
            if pixels(work / dst, size, rows=3) != reference[size]:
                raise ValueError(f"{dst}: packed samples differ from the single-threaded CMM")
        print(f"PASS packed {mode.upper()}: both 8CLR rasters match with three-row strips")
        if args.link:
            options = ["--cpu-grid-threads", "4"] if mode == "cpu" else ["--gpu-grid"]
            if grid_table(link, work, f"{mode}.icc", *options) != ordinary:
                raise ValueError(f"{mode}: A2B0 differs from the ordinary CMM")
            print(f"PASS {mode.upper()} grid: A2B0 matches the ordinary CMM")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--apply", type=Path, required=True, help="path to iccApplyProfiles")
    parser.add_argument("--link", type=Path, help="path to iccApplyToLink for grid comparisons")
    parser.add_argument("--from-xml", type=Path, required=True, help="path to iccFromXml")
    parser.add_argument("--require-fused", action="store_true", help="require two fused CPU applications")
    parser.add_argument("--require-gpu", action="store_true", help="fail if no compatible GPU is available")
    with tempfile.TemporaryDirectory(prefix="iccdev-packed-") as directory:
        smoke(parser.parse_args(), Path(directory))
