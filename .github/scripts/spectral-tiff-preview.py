#!/usr/bin/env python3
# Copyright (c) International Color Consortium.
# SPDX-License-Identifier: BSD-3-Clause
# See LICENSE.md for the complete license text.

"""Write illustrative PNG sidecars for a multi-sample TIFF (no colour management)."""

import argparse
import json
import math
from pathlib import Path
import re
import sys

try:
    import numpy as np
    from PIL import Image
    import tifffile
except ImportError as error:
    raise SystemExit(
        "requires numpy, Pillow, and tifffile; LZW input also needs imagecodecs"
    ) from error


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description=(
            "Write an illustrative RGB projection and optional grayscale band PNGs "
            "from the first IFD of a multi-sample TIFF. No ICC transform is applied."
        )
    )
    parser.add_argument("input", type=Path, help="multi-sample input TIFF")
    parser.add_argument("output", type=Path, help="illustrative RGB output PNG")
    parser.add_argument(
        "--rgb-bands", required=True, metavar="R,G,B",
        help="three distinct, zero-based input sample indexes for display R/G/B",
    )
    parser.add_argument(
        "--bands-dir", type=Path,
        help="also write one grayscale PNG per input sample to this directory",
    )
    parser.add_argument(
        "--metadata-json", type=Path,
        help="write input, band-selection, display-scale, and wavelength provenance",
    )
    parser.add_argument(
        "--start-nm", type=float,
        help="caller-supplied wavelength of sample 0; requires --step-nm",
    )
    parser.add_argument(
        "--step-nm", type=float,
        help="caller-supplied wavelength increment; requires --start-nm",
    )
    parser.add_argument(
        "--gamma", type=float, default=1.0,
        help="display exponent after linear dtype scaling (default: 1.0)",
    )
    return parser.parse_args()


def parse_rgb_bands(value: str, sample_count: int) -> tuple[int, int, int]:
    tokens = [token.strip() for token in value.split(",")]
    if len(tokens) != 3 or any(re.fullmatch(r"[0-9]+", token) is None for token in tokens):
        raise ValueError("--rgb-bands needs three zero-based decimal indexes: R,G,B")
    indexes = tuple(int(token) for token in tokens)
    if len(set(indexes)) != 3:
        raise ValueError("--rgb-bands indexes must be distinct")
    if any(index >= sample_count for index in indexes):
        raise ValueError(f"--rgb-bands index must be below SamplesPerPixel ({sample_count})")
    return indexes


def check_options(args: argparse.Namespace) -> None:
    if (args.start_nm is None) != (args.step_nm is None):
        raise ValueError("--start-nm and --step-nm must be supplied together")
    if args.start_nm is not None:
        if not math.isfinite(args.start_nm) or args.start_nm < 0:
            raise ValueError("--start-nm must be a finite non-negative number")
        if not math.isfinite(args.step_nm) or args.step_nm <= 0:
            raise ValueError("--step-nm must be a finite positive number")
    if not math.isfinite(args.gamma) or args.gamma <= 0:
        raise ValueError("--gamma must be a finite positive number")
    if args.output.suffix.lower() != ".png":
        raise ValueError("output must have a .png extension")
    if args.output.resolve() == args.input.resolve():
        raise ValueError("output PNG must differ from input TIFF")
    if args.metadata_json is not None:
        if args.metadata_json.resolve() in (args.input.resolve(), args.output.resolve()):
            raise ValueError("metadata JSON must differ from input and output")
    if args.bands_dir is not None and args.bands_dir.resolve() == args.input.resolve():
        raise ValueError("band output directory must differ from input TIFF")


def load_samples(path: Path) -> tuple[np.ndarray, dict]:
    with tifffile.TiffFile(path) as tiff:
        if not tiff.pages:
            raise ValueError("input TIFF has no IFDs")
        page = tiff.pages[0]
        axes = page.axes
        sample_count = int(page.samplesperpixel)
        if sample_count < 3 or axes.count("S") != 1:
            raise ValueError("first IFD needs at least three samples and one sample axis")
        samples = page.asarray()
        info = {
            "width": int(page.imagewidth),
            "height": int(page.imagelength),
            "samples_per_pixel": sample_count,
            "dtype": str(page.dtype),
            "axes": axes,
            "compression": page.compression.name,
            "photometric": page.photometric.name,
            "tiled": bool(page.is_tiled),
        }
    if samples.ndim != 3 or len(axes) != 3:
        raise ValueError(f"expected a three-dimensional first IFD, got {samples.shape}")
    samples = np.moveaxis(samples, axes.index("S"), -1)
    if samples.shape != (info["height"], info["width"], sample_count):
        raise ValueError(f"decoded shape does not match TIFF tags: {samples.shape}")
    if np.issubdtype(samples.dtype, np.unsignedinteger):
        info["scale"] = {
            "mode": "unsigned-dtype-range", "low": 0,
            "high": int(np.iinfo(samples.dtype).max),
        }
    elif np.issubdtype(samples.dtype, np.floating):
        if not np.isfinite(samples).all():
            raise ValueError("floating-point samples contain NaN or infinity")
        info["scale"] = {"mode": "float-0-to-1-clipped", "low": 0, "high": 1}
    else:
        raise ValueError(f"unsupported sample dtype for previews: {samples.dtype}")
    return samples, info


def to_png_plane(values: np.ndarray, scale: dict, gamma: float) -> np.ndarray:
    normalized = np.clip(values.astype(np.float32) / scale["high"], 0.0, 1.0)
    return np.uint8(np.rint(np.power(normalized, gamma) * 255.0))


def check_destination(path: Path) -> None:
    if path.is_symlink() or (path.exists() and not path.is_file()):
        raise ValueError(f"output must be a regular file, not a link or directory: {path}")


def run(args: argparse.Namespace) -> None:
    check_options(args)
    if not args.input.is_file():
        raise ValueError(f"input TIFF not found: {args.input}")
    samples, info = load_samples(args.input)
    indexes = parse_rgb_bands(args.rgb_bands, info["samples_per_pixel"])
    if args.bands_dir is not None:
        if args.bands_dir.is_symlink() or (args.bands_dir.exists() and not args.bands_dir.is_dir()):
            raise ValueError(f"band output must be a directory, not a link or file: {args.bands_dir}")
        if args.bands_dir.exists() and args.bands_dir.samefile(args.input):
            raise ValueError("band output directory must differ from input TIFF")
        band_paths = [args.bands_dir / f"band_{index:03d}.png" for index in range(info["samples_per_pixel"])]
        if args.output.resolve() in (path.resolve() for path in band_paths):
            raise ValueError("output RGB PNG must differ from band PNG paths")
        if args.metadata_json is not None and args.metadata_json.resolve() in (path.resolve() for path in band_paths):
            raise ValueError("metadata JSON must differ from band PNG paths")
    else:
        band_paths = []
    destinations = [args.output, *band_paths, *([args.metadata_json] if args.metadata_json else [])]
    seen_paths = set()
    seen_inodes = {}
    for path in destinations:
        check_destination(path)
        resolved = path.resolve()
        if resolved in seen_paths:
            raise ValueError(f"output destination repeated: {path}")
        seen_paths.add(resolved)
        if path.exists() and path.samefile(args.input):
            raise ValueError(f"output aliases input TIFF: {path}")
        if path.exists():
            stat = path.stat()
            inode = (stat.st_dev, stat.st_ino)
            if inode in seen_inodes:
                raise ValueError(f"output destinations alias each other: {seen_inodes[inode]}, {path}")
            seen_inodes[inode] = path
    for resolved in seen_paths:
        for parent in resolved.parents:
            if parent in seen_paths:
                raise ValueError(f"output file also requested as a directory: {parent}")
    for path in destinations:
        path.parent.mkdir(parents=True, exist_ok=True)

    scale = info["scale"]
    rgb = np.stack(
        [to_png_plane(samples[:, :, index], scale, args.gamma) for index in indexes], axis=-1
    )
    Image.fromarray(rgb, "RGB").save(args.output)
    for index, path in enumerate(band_paths):
        Image.fromarray(to_png_plane(samples[:, :, index], scale, args.gamma), "L").save(path)

    if args.metadata_json is not None:
        wavelengths = None
        if args.start_nm is not None:
            wavelengths = {
                "provenance": "caller-supplied (not read from TIFF or ICC)",
                "start_nm": args.start_nm,
                "step_nm": args.step_nm,
                "rgb_nm": [args.start_nm + index * args.step_nm for index in indexes],
            }
        report = {
            "schema": "iccdev-spectral-preview/v1",
            "input": str(args.input),
            "input_ifd": 0,
            "output_rgb_png": str(args.output),
            "illustrative_only": True,
            "icc_transform_applied": False,
            "width": info["width"],
            "height": info["height"],
            "samples_per_pixel": info["samples_per_pixel"],
            "dtype": info["dtype"],
            "axes": info["axes"],
            "compression": info["compression"],
            "photometric": info["photometric"],
            "tiled": info["tiled"],
            "rgb_band_indexes": list(indexes),
            "wavelengths": wavelengths,
            "display": {**scale, "gamma": args.gamma, "shared_across_bands": True},
            "band_pngs": [str(path) for path in band_paths],
        }
        args.metadata_json.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"wrote illustrative RGB PNG: {args.output}")
    if band_paths:
        print(f"wrote {len(band_paths)} grayscale band PNGs: {args.bands_dir}")
    if args.metadata_json is not None:
        print(f"wrote metadata: {args.metadata_json}")


def main() -> int:
    args = parse_args()
    try:
        run(args)
    except (OSError, ValueError, RuntimeError, tifffile.TiffFileError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
