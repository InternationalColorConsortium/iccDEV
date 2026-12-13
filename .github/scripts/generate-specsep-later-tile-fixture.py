#!/usr/bin/env python3
# Copyright (c) International Color Consortium.
# SPDX-License-Identifier: BSD-3-Clause

"""Generate the malformed later-depth-tile TIFF regression fixture."""

from __future__ import annotations

import argparse
import hashlib
import os
from pathlib import Path
import struct


ROOT = Path(__file__).resolve().parents[2]
DEFAULT_SOURCE = ROOT / "Testing/Spectral/volume/rgba-raw-z2.tif"
DEFAULT_OUTPUT = ROOT / "Testing/Spectral/invalid/depth-tile-later-count-oob.tif"
EXPECTED_SOURCE_SHA256 = (
    "75ce15c9bf349d917762bbaecad21c04e1ae4aa3ecadf485daefb47483465777"
)
TIFF_TAG_TILE_BYTE_COUNTS = 325
TIFF_TYPE_SHORT = 3
TIFF_TYPE_LONG = 4
MALFORMED_TILE_INDEX = 2
MALFORMED_TILE_BYTE_COUNT = 0xFFFFFFF0


def sha256(data: bytes | bytearray) -> str:
    return hashlib.sha256(data).hexdigest()


def generate(source: Path, output: Path) -> str:
    # Two paths can name one file without resolving to the same string (a hard
    # link), and writing the output would then rewrite the source in place.
    if source.resolve() == output.resolve() or (
        output.exists() and os.path.samefile(source, output)
    ):
        raise ValueError("source and output paths must differ")

    original = source.read_bytes()
    actual_digest = sha256(original)
    if actual_digest != EXPECTED_SOURCE_SHA256:
        raise ValueError(
            f"unexpected source digest {actual_digest}; expected "
            f"{EXPECTED_SOURCE_SHA256}"
        )

    data = bytearray(original)
    if data[:2] == b"II":
        endian = "<"
    elif data[:2] == b"MM":
        endian = ">"
    else:
        raise ValueError("source is not a TIFF file")
    if struct.unpack_from(endian + "H", data, 2)[0] != 42:
        raise ValueError("source is not a classic TIFF file")

    ifd_offset = struct.unpack_from(endian + "I", data, 4)[0]
    if ifd_offset + 2 > len(data):
        raise ValueError("source first IFD is out of range")
    entry_count = struct.unpack_from(endian + "H", data, ifd_offset)[0]

    byte_count_entry = None
    for index in range(entry_count):
        entry_offset = ifd_offset + 2 + index * 12
        if entry_offset + 12 > len(data):
            raise ValueError("source IFD entry is out of range")
        tag = struct.unpack_from(endian + "H", data, entry_offset)[0]
        if tag == TIFF_TAG_TILE_BYTE_COUNTS:
            byte_count_entry = entry_offset
            break
    if byte_count_entry is None:
        raise ValueError("source has no TileByteCounts tag")

    value_type, value_count, value_offset = struct.unpack_from(
        endian + "HII", data, byte_count_entry + 2
    )
    if value_type != TIFF_TYPE_SHORT or value_count <= MALFORMED_TILE_INDEX:
        raise ValueError("source TileByteCounts layout changed")
    array_size = value_count * 2
    array_offset = byte_count_entry + 8 if array_size <= 4 else value_offset
    if array_offset + array_size > len(data):
        raise ValueError("source TileByteCounts array is out of range")
    counts = list(struct.unpack_from(endian + f"{value_count}H", data, array_offset))
    if not all(counts):
        raise ValueError("source contains an empty tile")

    while len(data) % 4:
        data.append(0)
    long_array_offset = len(data)
    counts[MALFORMED_TILE_INDEX] = MALFORMED_TILE_BYTE_COUNT
    data.extend(struct.pack(endian + f"{value_count}I", *counts))

    struct.pack_into(endian + "H", data, byte_count_entry + 2, TIFF_TYPE_LONG)
    struct.pack_into(endian + "I", data, byte_count_entry + 8, long_array_offset)

    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(data)
    return sha256(data)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=DEFAULT_SOURCE)
    parser.add_argument("--output", type=Path, default=DEFAULT_OUTPUT)
    args = parser.parse_args()
    digest = generate(args.source, args.output)
    print(f"{digest}  {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
