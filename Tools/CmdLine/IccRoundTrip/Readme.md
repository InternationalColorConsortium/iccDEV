# IccRoundTrip

`iccRoundTrip` evaluates round-trip colorimetric behavior for rendering intents
in a profile.

## Usage

Run without arguments to print the current command syntax and supported options:

```sh
iccRoundTrip
```

A completed evaluation prints two sets of DeltaE measurements. An optional
PRMG skip leaves those measurements available. If the main evaluation exceeds
the sampling limit, the tool prints `Skipped` and exits 2. Other evaluation
errors exit 1.

## Forward-only input profiles

[ICC.1:2022 §8.3.2](https://www.color.org/specifications/ICC.1-2022-05.pdf)
requires `A2B0` for a LUT-based Input profile and permits the reverse
tags to be absent. If evaluation fails for lack of a reverse transform,
`iccRoundTrip` identifies the missing PCS-to-device direction and exits 1.
No colour difference can be calculated for this case. A working matrix/TRC
inverse still permits evaluation.

## GPU grid evaluation

On Windows and Linux/WSL, builds with `ICCDEV_LOCAL_PACKED_GPU=ON` provide
`--gpu-grid` for v2 RGB/Lab display profiles with forward and reverse cubic
LUT8 tables, identity curves and identity matrices. Use relative colorimetric
intent (`1`) and colorimetric tags (`use_mpe=0`).

From the repository root, generate the example profile and compare the
ordinary and GPU reports for the same grid.

```sh
iccFromXml Testing/V2/v2RgbLut8.xml rgb-lut8.icc
iccRoundTrip rgb-lut8.icc 1 0
iccRoundTrip --gpu-grid rgb-lut8.icc 1 0
```

## See Also

- [CLI tool reference](../../../docs/tools-cli-reference.md)
- [Testing profiles](https://github.com/InternationalColorConsortium/iccDEV/blob/master/Testing/README.md)
