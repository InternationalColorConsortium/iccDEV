# IccRoundTrip

`iccRoundTrip` evaluates round-trip colorimetric behavior for rendering intents
in a profile.

## Usage

Run without arguments to print the current command syntax and supported options:

```sh
iccRoundTrip
```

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
