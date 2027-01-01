# IccApplyNamedCmm

`iccApplyNamedCmm` applies one or more ICC/iccMAX profiles to text-based sample
data. It writes transformed values to stdout unless a configured destination
file is selected.

## Usage

Print the current command syntax and supported options:

```sh
iccApplyNamedCmm --help
```

Example input data files are under `Testing/ApplyDataFiles/`. The last
digit of a packed selector is the rendering intent. Black point compensation
supports `40`-`42`, not absolute intent. For named colors, use `110`-`113`
for colorimetric data, `120`-`123` for spectral data or `130`-`133` for
device coordinates. The profile must provide the requested data.

## Media white under relative and absolute colorimetric intents

From `Testing/`, apply the same v2.1 CMYK profile with tetrahedral interpolation
and change only the final argument.

```sh
iccApplyNamedCmm ApplyDataFiles/cmykFloat.txt 0:8 1 Issues/987/Coated_Fogra39L_VIGC_300.icc 1
iccApplyNamedCmm ApplyDataFiles/cmykFloat.txt 0:8 1 Issues/987/Coated_Fogra39L_VIGC_300.icc 3
```

The fifth sample has no ink (CMYK 0, 0, 0, 0). Media-relative intent (`1`)
maps paper white to Lab (100, 0, 0). ICC-absolute intent (`3`) gives
Lab (95.02734375, -0.00512695, -2.00608826) for this paper.

Equations (4)–(6) in ICC.1:2022 section 6.3.2.2 scale each relative XYZ
component by the ratio of media white to PCS white. At paper white, the
result is the profile's `mediaWhitePointTag` (`wtpt`) in XYZ. To check this
sample independently in MATLAB, use the ICC D50 white from section 6.3.4.3,
Table 14, as the Lab reference.

```matlab
f = iccread('Issues/987/Coated_Fogra39L_VIGC_300.icc');
lab = xyz2lab(f.MediaWhitePoint, 'WhitePoint', [0.9642 1 0.8249]);
fprintf('%.15g %.15g %.15g\n', lab)
```

MATLAB gives (95.0273472628145, -0.00515020128982746, -2.00608697062314).
Each Lab component differs from the CLI result by less than 0.000024.

The issue #3258 CTests sample each intent with `iccApplyToLink` and read
paper white at the first CLUT node of the generated CMYK-to-Lab DeviceLink.
The expected v4 Lab16 words are (65535, 32896, 32896) for relative intent
and (62276, 32895, 32380) for absolute intent, with one code of rounding
tolerance per channel. This also checks conversion of the source's legacy
Lab encoding to the v4 encoding in the `mAB` tag.

```sh
ctest --test-dir out/linux-clang-coverage -R '^iccdev[.]issue-3258-' -V
```

## Named Color Overprint Variants

The JSON `transform` field for a NamedColor stage selects on two
axes that mirror the non-named `color` / `colorimetric` / `spectral`
triad, plus a `namedDevice` stem that reads the device-side member.
The **output-side stem** pins which array member the lookup reads;
the **overprint suffix** picks the spectral substrate variant
(applies only when the stem is `named` or `namedSpectral`):

| Surface | Over white | Over black | Over gray |
|---------|------------|------------|-----------|
| `transform` stem `named` — output side auto (legacy heuristic) | `"named"` | `"namedOnBlack"` | `"namedOnGray"` |
| `transform` stem `namedColorimetric` — pinned to `nmclPcsDataMbr` (suffix is a no-op) | `"namedColorimetric"` | `"namedColorimetricOnBlack"` | `"namedColorimetricOnGray"` |
| `transform` stem `namedSpectral` — pinned to the overprint spectral member | `"namedSpectral"` | `"namedSpectralOnBlack"` | `"namedSpectralOnGray"` |
| `transform` stem `namedDevice` — pinned to `nmclDeviceDataMbr` (no overprint suffix accepted) | `"namedDevice"` | — | — |
| Legacy CLI overprint (add to the packed selector) | no addition | `+1000000` | `+2000000` |

`named` is the auto / legacy stem: if `useD2BxB2Dx` is true and the
profile declares a `spectralPCS`, the named transform's output side is
the spectralPCS (reads the overprint-correct spectral member);
otherwise it is the profile's colorimetric PCS (reads `nmclPcsDataMbr`).
`namedColorimetric` pins reads to `nmclPcsDataMbr` and fails with
`icCmmStatBadTintXform` when an entry does not carry that member.
`namedSpectral` pins reads to the spectral array member selected by the
overprint suffix and fails with `icCmmStatBadTintXform` when that
member is absent. `namedDevice` pins reads to `nmclDeviceDataMbr` (or
the legacy `deviceCoords` struct field on a v4 `CIccTagNamedColor2`
profile) and sets the xform's destination to the profile's
`colorSpace`; it fails with `icCmmStatBadTintXform` when the device
member is absent. The overprint suffix is a no-op on
`namedColorimetric*` and not accepted on `namedDevice`, because neither
the PCS nor the device member varies by substrate.

Examples — three transforms that exercise the over-black variant of a
named color, differing in PCS-side stem:

```jsonc
// PCS-side auto (legacy heuristic; over-black selected via the
// overprint suffix).  Whether the lookup reads the spectral member
// or nmclPcsDataMbr depends on useD2BxB2Dx and whether spectralPCS
// is declared in the profile header.
{
  "iccFile": "Named/NamedColor.icc",
  "intent": "absolute",
  "transform": "namedOnBlack"
}

// Pinned colorimetric -- reads nmclPcsDataMbr only.  Fails if the
// matched entry has no nmclPcsDataMbr (e.g. the over-black 'spcb'
// member alone is not sufficient -- there is no spectral integration
// fall-back).
{
  "iccFile": "Named/NamedColor.icc",
  "intent": "absolute",
  "transform": "namedColorimetricOnBlack"
}

// Pinned spectral -- reads icSigNmclSpectralOverBlackMbr ('spcb').
// Equivalent to "namedOnBlack" + "useD2BxB2Dx": true but does not
// depend on the legacy heuristic.  Fails if 'spcb' is absent for
// the matched entry.
{
  "iccFile": "Named/NamedColor.icc",
  "intent": "absolute",
  "transform": "namedSpectralOnBlack"
}
```

```sh
# Legacy CLI: absolute (intent=3) + over-black (+1000000) = 1000003
iccApplyNamedCmm <data> 0 1 Named/NamedColor.icc 1000003
```

The two overprint codes are alternatives, not bits: over-black and
over-gray name mutually exclusive array members, so `+3000000` is
refused rather than treated as a request for both (it used to decode
as plain over-white and exit 0 -- #2190).

If the profile lacks the requested array member for any named color the
apply hits, `Apply` fails with `icCmmStatBadTintXform` rather than
silently falling back to a different member; this surfaces the
misconfiguration so it can be corrected.

Library API: direct CMM users can set the overprint by attaching a
`CIccCreateNamedColorXformHint` (with `nOverprintType` set to
`icNamedColorOverWhite`, `icNamedColorOverBlack`, or
`icNamedColorOverGray`) to the hint manager before calling
`CIccCmm::AddXform`, and choose the output-side axis via the `nLutType`
argument (`icXformLutNamedColor`, `icXformLutNamedColorimetric`,
`icXformLutNamedSpectral`, or `icXformLutNamedDevice`).

## Legacy Dump Format

When the destination is a pixel space, each input data row produces one
output line:

```
<applied values...>   ;{ "<source name>" }   <source tint>
```

The trailing `;{ "name" } tint` comment echoes the input back so the
mapping between source and applied value is unambiguous. The tint
token is the value supplied in the colorData `"v"` field (or the
trailing number on a legacy `{ "Silver" } 0.5`-style data row). An
absent `"v"` leaves the token off entirely and the apply path uses
tint=1.0 by default. Tint values of exactly 1.0 are still echoed
verbatim -- they used to be suppressed, which made the S5/S6/S7
overprint scenarios for the *Hybrid Printer With Overprint Simulation*
ICS look as though no tint had been supplied.

## FOGRA39 black point compensation

From `Testing`, compare relative colorimetric intent with and without black
point compensation (BPC) on both profiles.

```bash
iccApplyNamedCmm JsonCli/cli-float.txt 3:10 1 sRGB_v4_ICC_preference.icc 1 Issues/987/Coated_Fogra39L_VIGC_300.icc 1
iccApplyNamedCmm JsonCli/cli-float.txt 3:10 1 sRGB_v4_ICC_preference.icc 41 Issues/987/Coated_Fogra39L_VIGC_300.icc 41
```

The first RGB sample is (0.5, 0.5, 0.5). At revision `2f6c5ac` Windows
ClangCL and Ubuntu Clang agree. The table gives K as a percentage of full ink.

| Transform | BPC off | BPC on |
| --- | ---: | ---: |
| iccDEV, tetrahedral | 41.43426418 | 41.44916236 |
| Little CMS 2.17, precalculation off | 41.4313 | 41.4313 |

The issue #3260 CTest samples the BPC-enabled transform with
`iccApplyToLink`. It checks the binary DeviceLink layout and the encoded
CMYK values at blue, mid-gray and red. Mid-gray K rounds to 27164 with BPC
and 27154 without it. These are regression values for this profile pair.
The check follows the tag table to the RGB-to-CMYK DeviceLink's `A2B0` tag
and reads its `mAB` CLUT. ICC.1:2022 sections 7.2 and 8.6 describe the header
and DeviceLink tags. Section 10.12, Tables 45 and 46, defines the CLUT offset,
grid, precision and sample order. For this 3-by-3-by-3 grid, blue varies
fastest, so nodes 2, 13 and 18 are blue, mid-gray and red. The check allows
one 16-bit code per channel around the CMYK values above. The ink values
depend on the profiles and the CMM. Run `ctest -R '^iccdev[.]issue-3260-' -V`
in a build directory configured with `-DICCDEV_ENABLE_CTEST=ON`.

MATLAB R2026b provides an independent relative-colorimetric baseline.
Its [ICC transform](https://www.mathworks.com/help/images/ref/makecform.html)
has no separate BPC switch. From `Testing`, the following gives 41.431296%
K (27152/65535) with the Image Processing Toolbox.

```matlab
s = iccread('sRGB_v4_ICC_preference.icc');
f = iccread('Issues/987/Coated_Fogra39L_VIGC_300.icc');
c = makecform('icc', s, f, 'SourceRenderingIntent', 'relativecolorimetric', ...
              'DestRenderingIntent', 'relativecolorimetric');
cmyk = applycform([0.5 0.5 0.5], c);
disp(100 * cmyk(4))
```

For the independent comparison run each command and enter 127.5 for each
RGB channel, then `q` to quit.

```bash
transicc -i sRGB_v4_ICC_preference.icc -o Issues/987/Coated_Fogra39L_VIGC_300.icc -t1 -c0
transicc -i sRGB_v4_ICC_preference.icc -o Issues/987/Coated_Fogra39L_VIGC_300.icc -t1 -c0 -b
```

Little CMS detects source and destination black Y values of 0.01249741
and 0.01238647. Its matrix and normalized offset differ from identity by
0.000494 in total absolute value. This falls below the
[0.002 threshold](https://github.com/mm2/Little-CMS/blob/lcms2.17/src/cmscnvrt.c#L298-L318),
so its [Lab connection](https://github.com/mm2/Little-CMS/blob/lcms2.17/src/cmscnvrt.c#L424-L431)
omits the adjustment. Compare each engine with itself to isolate the effect
of BPC. [ICC.2:2023, A.1.9](https://www.color.org/specification/ICC.2-2023.pdf#page=197)
refers to ISO 18619 for the operation. These observations do not establish
an ISO conformance tolerance.

## See Also

- [CLI tool reference](../../../docs/tools-cli-reference.md)
- <a href="https://github.com/InternationalColorConsortium/iccDEV/blob/master/Testing/README.md">Testing profiles</a>
- [IccConnect library](../../../docs/icc-connect.md) — JSON-driven setup
  used by the `-cfg` form.
