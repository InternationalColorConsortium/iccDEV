# IccApplyToLink

`iccApplyToLink` builds an ICC DeviceLink profile or `.cube` LUT by applying a
sequence of ICC profiles. It supports rendering intent, LUT size, interpolation,
and Profile Connection Condition controls.

## Usage

Run without arguments to print the current command syntax and supported options:

```sh
iccApplyToLink
```

Command shape:

```sh
iccApplyToLink dst_link_file link_type lut_size option title range_min range_max first_transform interp profile_file_path rendering_intent [...]
```

Key arguments:

| Argument | Values |
|----------|--------|
| `link_type` | `0` writes an ICC DeviceLink profile; `1` writes a `.cube` text LUT. Other values are rejected. |
| `lut_size` | Integer grid size from `2` through `255`. |
| `option` with `link_type=0` | `0` writes a version 4 profile; `1` writes a version 5 profile. |
| `option` with `link_type=1` | Decimal places for `.cube` table rows, from `0` through `20`. |
| `first_transform` | `0` uses the destination transform from the first profile; `1` uses the source transform from the first profile. |
| `interp` | `0` linear interpolation; `1` tetrahedral interpolation. |
| `rendering_intent` | Base intent `0`-`3` plus decimal-coded modifiers, read as independent columns: the tens digit is the transform-lookup type (`icXformLutType`, reachable values `0`-`9`; `+10` drops the D2Bx/B2Dx tags and `+40` adds black-point compensation), `+100` requests luminance matching, and `+1000` uses a V5 sub-profile if present. A negative code is rejected (#2268). |

For a CMYK output profile to RGB color-space profile chain, use the first
profile as a source transform and write a DeviceLink profile:

```sh
iccApplyToLink GRACoL_to_sRGB.icc 0 2 1 "GRACoL_to_sRGB" 0 1 1 0 GRACoL2006_Coated1v2.icc 1 sRGB_v4_ICC_preference.icc 0
```

`.cube` output requires both source and destination spaces to have exactly three
channels. In the table, the red input varies fastest, then green, then blue.
For example, this command rounds the table rows to integers and writes
`LUT_3D_INPUT_RANGE 0.125 0.875` in the header:

```sh
iccApplyToLink rgb.cube 1 2 0 RGB 0.125 0.875 1 0 Testing/sRGB_v4_ICC_preference.icc 1 Testing/sRGB_v4_ICC_preference.icc 1
```

## Sampling a DeviceLink on the GPU or CPU

On Windows and Linux/WSL, builds with `ICCDEV_LOCAL_PACKED_GPU=ON` provide
`--gpu-grid` and `--cpu-grid-threads N`. Both accept a single forward
RGB-to-`8CLR` trilinear CLUT DeviceLink, intent 0 or 1, and version 5
DeviceLink output. From the repository root, sample the same 17 × 17 × 17
grid with the GPU or four CPU workers.

```sh
iccFromXml Testing/CLUT/avx2-3d-8-output.xml eight.icc
iccApplyToLink --gpu-grid gpu-link.icc 0 17 1 "Eight inks" 0 1 1 0 eight.icc 1
iccApplyToLink --cpu-grid-threads 4 cpu-link.icc 0 17 1 "Eight inks" 0 1 1 0 eight.icc 1
```

Compare the 4,913 nodes in the output profiles' `A2B0` tables. ICC headers
can differ in creation time and profile ID.

## Telemetry and Evidence

Global options can appear before or after the positional command form:

```sh
iccApplyToLink output.cube 1 17 6 "sRGB cube" 0 1 0 0 sRGB.icc 1 \
  --telemetry=jsonl --telemetry-file link.jsonl \
  --evidence-file link-evidence.json
```

Configure `ICCDEV_ENABLE_TELEMETRY=ON` to use
`--telemetry=off|human|jsonl`, `--telemetry-file FILE`, and
`--evidence-file FILE`; legacy single-dash spellings remain accepted. Human
telemetry uses UTC timestamps and is written to stderr. JSONL records
`run_started`, `transform_ready`,
and completion or failure; the evidence sidecar includes the link output, grid
size/node count, elapsed time, and node throughput. Human telemetry reports
timestamped LUT progress at the first and last node and about once per second
during long runs. It replaces the legacy
percentage display so a combined console log has one progress view.

## See Also

- [CLI tool reference](../../../docs/tools-cli-reference.md)
- [IccFromCube](../IccFromCube/Readme.md)
