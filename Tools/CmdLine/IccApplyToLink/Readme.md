# IccApplyToLink

`iccApplyToLink` builds an ICC DeviceLink profile or `.cube` LUT by applying a
sequence of ICC profiles. It supports rendering intent, LUT size, interpolation,
and Profile Connection Condition controls.

## Usage

Use the help option to print the current command syntax and supported options.

```sh
iccApplyToLink --help
```

Supply the output settings followed by at least one profile and intent.

```sh
iccApplyToLink dst_link_file link_type lut_size option title range_min range_max first_transform interp profile_file_path rendering_intent [...]
```

| Argument | Values |
|----------|--------|
| `link_type` | `0` writes an ICC DeviceLink profile; `1` writes a `.cube` text LUT. Other values are rejected. |
| `lut_size` | Integer grid size from `2` through `255`. |
| `option` with `link_type=0` | `0` writes a version 4.3 profile with a 2-byte mAB CLUT; `1` writes a version 5 profile. |
| `option` with `link_type=1` | Digits after the decimal point for `.cube` LUT samples, from `0` through `20`. Non-default `DOMAIN_MIN`/`DOMAIN_MAX` metadata is written with enough significant digits to preserve its values. |
| `first_transform` | `0` uses the destination transform from the first profile; `1` uses the source transform from the first profile. |
| `interp` | `0` linear interpolation; `1` tetrahedral interpolation while sampling the input profile transforms. It does not prescribe interpolation by a later consumer of the generated link. |
| `rendering_intent` | Base intent `0`-`3` plus decimal-coded modifiers, read as independent columns: the tens digit is the transform-lookup type (`icXformLutType`, reachable values `0`-`9`; `+10` drops the D2Bx/B2Dx tags and `+40` adds black-point compensation), `+100` requests luminance matching, and `+1000` uses a V5 sub-profile if present. A negative code is rejected (#2268). |

A DeviceLink can only be applied in the source direction. If it is the
first profile, set `first_transform` to `1`. For NamedColor profiles, use
`iccApplyNamedCmm` instead.

All stages used to create a DeviceLink must select the same base intent from
`0` through `3`. The tool records that intent in the generated profile header,
as required by ICC.1:2022 clauses 7.2.15 and 8.6 and ICC.2:2023 clauses 7.2.17
and 8.6. A mixed-intent chain is rejected for DeviceLink output because its
single header field cannot describe that chain accurately. Cube output has no
ICC profile header and continues to permit mixed base intents.

`+100` and `+1000` are the canonical modifier spellings. For compatibility
with existing command corpora, any non-zero hundreds digit enables luminance
matching and any positive value above the hundreds column enables V5-subprofile
selection; the final two digits retain the transform type and base intent.
`iccApplyProfiles`, `iccApplyNamedCmm`, and `iccApplySearch` use a different,
wider positional encoding through `CIccCfgProfileSequence`; do not transfer
their modifier weights to this tool.

For a CMYK output profile to RGB color-space profile chain, use the first
profile as a source transform and write a DeviceLink profile:

```sh
iccApplyToLink GRACoL_to_sRGB.icc 0 2 1 "GRACoL_to_sRGB" 0 1 1 0 GRACoL2006_Coated1v2.icc 1 sRGB_v4_ICC_preference.icc 1
```

`.cube` output requires both source and destination spaces to have exactly three
channels. It follows Adobe Cube LUT Specification 1.0 for its three-component
`DOMAIN_MIN`/`DOMAIN_MAX` keywords and table order: red varies fastest, then
green, then blue. A quote in the requested title is represented as `\x22`
because the Cube format excludes the quote delimiter from title text and
defines no escape sequence for it.

The following command rounds the table rows to integers and writes
`DOMAIN_MIN 0.125 0.125 0.125` and the corresponding three-component maximum in the header.

```sh
iccApplyToLink rgb.cube 1 2 0 RGB 0.125 0.875 1 0 Testing/sRGB_v4_ICC_preference.icc 1 Testing/sRGB_v4_ICC_preference.icc 1
```

The endpoints and their positive difference must fit in a 32-bit float.
If a transform fails, the tool reports the one-based node number or the
first node in the failed block. For NaN or infinity it identifies the exact
node and output channel. Both errors stop processing before the destination
is opened. Cube domains and samples must lie within `[-1e37, 1e37]`
(Adobe Cube 1.0 section 5.4). Within those limits, values outside `[0, 1]`
are preserved subject to the chosen decimal precision.

Each transform stage accepts the following arguments. An environment
signature is exactly four characters.

```text
[-ENV:cccc value ...] profile_file_path rendering_intent [-PCC connection_conditions_path]
```

Repeat the complete stage to build a multi-profile chain. Environment controls
apply to the profile that follows them; a PCC applies to the profile immediately
before it. Environment values must be finite numbers. They are supplied to the
profile as 32-bit CMM environment values keyed by the exact four-character
signature; calculator profiles can therefore change their results in response
to controls such as `-ENV:ambL 30`.

The DeviceLink structures follow ICC.1:2022 clauses 8.6 and 10.12 for the V4
mAB output, and ICC.2:2023 clauses 8.6, 9.2.1, 11.2.2.2, and 11.2.3 for the V5
MPE output. The tool currently labels its V4 output as version 4.3; ICC.1:2022
itself identifies version 4.4 for that specification edition. Cube text output
is not defined by either ICC specification.

For V4 DeviceLinks, each xCLR endpoint must supply a legacy colorant table
with one entry per channel, even when the endpoint profile is V5. The tool
converts PCSXYZ values to D50 PCSLAB for both `clrt` and `clot`, preserving
channel order, names and already encoded Lab values (ICC.1:2010 clauses
8.6, 9.2.18 and 9.2.19; ICC.1:2022 clauses 8.6, 9.2.19 and 9.2.20).
It refuses V4 output if a required table is missing or has the wrong size.
ICC.1 Table 19 permits `2CLR` through `FCLR`. Use V5 output for `1CLR`,
`ncXXXX` or `LMS ` endpoints, even if they have a legacy colorant table.

The V4 `profileSequenceDescTag` uses aligned `multiLocalizedUnicodeType`
descriptions; missing source descriptions become the empty `mluc`
placeholders specified by ICC.1:2022 clause 10.19.

For V5 DeviceLinks with xCLR or ncXXXX endpoints, ICC.2:2023 clause 8.6
recommends `colorantInfoTag` and `colorantInfoOutTag`. V5 validation does
not require the legacy V4 tables.

Malformed command-line arguments are diagnosed on standard error. Successful
generation and legacy progress output remain on standard output.

## Sampling a DeviceLink on the GPU or CPU

On Windows and Linux/WSL, builds with `ICCDEV_LOCAL_PACKED_GPU=ON` provide
`--gpu-grid` and `--cpu-grid-threads N`. Both accept a single forward
RGB-to-`8CLR` DeviceLink, trilinear interpolation, intent 0 or 1 and V5
DeviceLink output. The input must have a single forward `A2B0` tag of type
`mpet` with exactly one 3-to-8 CLUT, equal grid dimensions and values in
`[0, 1]`. To create an eligible input, use option 1 (V5) and range 0 to 1.
The V4 `mAB` output of option 0 is ineligible. If the GPU rounding check
fails, use the CPU path. From the repository root, sample the same 17 × 17 × 17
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
