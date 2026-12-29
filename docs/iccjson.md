# Working with ICC Profiles Using IccJSON

IccJSON provides `iccToJson` and `iccFromJson` for converting ICC and iccMAX
profiles to and from human-readable JSON. Use this guide for the workflow and
profile shape. Detailed tag examples live in [ICC JSON tag types](iccjson-tag-types.md).

## Tools

```bash
iccToJson src_profile.icc dest_profile.json [-indent=N] [-sort]
iccFromJson src_profile.json dest_profile.icc [-noid] [-allow-file-imports]
```

- `-indent=N` uses N spaces per level. The default is 2 and the range is 0–20.
- `-sort` sorts object keys alphabetically and preserves array order.
- `-noid`: suppress writing the profile ID into the saved file
- `-allow-file-imports`: permit sidecar files in trusted local JSON; imports
  are disabled by default. `-no-file-imports` explicitly enforces that default
  for applications invoking the CLI.

Calculator definitions, CLUT data and tint-array data must use bare filenames.
The default opener reads them from the working directory. Every platform
rejects paths, drive or stream names, embedded NULs and Windows device names
such as `CON`, `NUL.txt` and `COM1` before calling a host-provided opener.
A refused import fails the conversion.

For a `TintArrayElement` file, `format` defaults to `text`. Separate numbers
with spaces, tabs, line breaks or commas. With `format` set to `binary`,
iccDEV reads big-endian float32 samples. The `arrayType` field selects the
encoding in the ICC profile. Each row contains one sample per output channel,
and ICC.2:2023 §11.2.14 requires at least two complete rows. Supply whole
codes from 0 to 255 for `uInt8ArrayType` and 0 to 65535 for `uInt16ArrayType`.
These ranges map to output values from 0 to 1. Export writes the samples
inline under `values`.

## Input Size Limit

`iccFromJson` and the JSON configuration readers bound the raw file before
parsing it, because the underlying parser has no effective size or nesting
limit of its own. The default bound is **128 MiB**, and a file above it is
refused with a diagnostic and a non-zero exit status, leaving no output file.

Builds that need a different bounded limit can configure
`-DICC_JSON_MAX_FILE_MB=<positive MiB value>`; values above 1024 are rejected
at CMake configuration time, and the compiled-in value is what the diagnostic
reports.

The opener checks each sidecar's reported length against the configured limit.
CLUT files also have a 64 MiB limit, so the smaller limit applies. CLUT and
tint-array readers use the reported length to size their reads.

Each calculator parse shares one budget of `ICC_JSON_MAX_FILE_MB` MiB across
sibling and nested imports. Reading a file again counts again. The reader
counts the bytes it receives even if a host stream reports no length. At
the limit it checks for one more byte. End of stream is accepted. An extra
byte fails the conversion and is never appended to the JSON text.

The profile document, each calculator import file, and the `-cfg` and color data
files read by the `iccApply` tools may also nest objects and arrays at most 256
levels deep. A deeper document is refused with a diagnostic and a non-zero exit
status before it is parsed.

Note that `iccToJson` can still emit documents larger than the bound, because
its output grows roughly linearly with `-indent`. Measured on the profile built
from `Testing/hybrid/CMYK-W_Overprint_Profile.xml` (3,721,864 bytes as `.icc`),
one of the largest the tracked corpus produces:

| `-indent` | emitted JSON | within the 128 MiB default |
|---|---|---|
| 2 (default) | 58,159,328 bytes (55.5 MiB) | yes |
| 4 | 97,444,884 bytes (92.9 MiB) | yes |
| 5 | 117,087,662 bytes (111.7 MiB) | yes |
| 6 | 136,730,440 bytes (130.4 MiB) | no |
| 20 (maximum) | 411,729,332 bytes (392.7 MiB) | no |

So a round trip holds for every tracked profile up to `-indent=5`; beyond that
a large profile can still produce a file this reader will not accept back.

Raise `ICC_JSON_MAX_FILE_MB` if that matters for a given build, but note what
the bound does and does not buy. It limits input bytes, which is only a proxy
for the memory the parser then commits, and the two are loosely coupled:
indentation inflates the file without inflating the parsed document, so peak
memory is governed by document shape rather than by file size.

| input | peak RSS | per input byte |
|---|---|---|
| profile at `-indent=2` (58.2 MB) | 79 MB | 1.4x |
| same profile at `-indent=0` (18.9 MB) | 79 MB | 4.3x |
| dense object of small pairs (10.9 MB) | 109 MiB | 10.5x |
| dense array of small values (20.0 MB) | 312 MiB | 16.3x |

At the 128 MiB default the worst of those shapes implies roughly 2 GiB of peak
resident memory, and raising the bound scales that proportionally.

After creating a profile, validate it with:

```bash
iccDumpProfile dest_profile.icc
```

## Typical Workflow

```bash
iccToJson input.icc input.json
# edit input.json
iccFromJson input.json output.icc
iccDumpProfile output.icc
```

If a struct member or a present array element cannot be serialized,
`iccToJson` exits with an error before opening the destination. Only an
empty array slot gets a JSON `null` type. Individual top-level tags can
still be omitted during export.

### MATLAB bindings

The MATLAB package provides shell-free wrappers around the same tools after
`iccToJson` and `iccFromJson` have been built. Add `matlab/` to the MATLAB path,
then use `iccdev.to_json` to obtain UTF-8 JSON text and `iccdev.from_json` to
return a `uint8` ICC byte column:

```matlab
json_text = iccdev.to_json(fullfile('Testing', ...
  'sRGB_v4_ICC_preference.icc'));
profile_bytes = iccdev.from_json(json_text);
```

`from_json` also accepts an existing JSON file path. Both wrappers require a
Java-enabled MATLAB or Octave runtime, preserve native parser diagnostics, and
do not produce ICC bytes after a failed conversion. See
[MATLAB bindings and QA](matlab-bindings.md) for the Release build targets and
the `test_json_bindings` round-trip coverage.

## JSON Structure

Every JSON profile is wrapped in a top-level `IccProfile` object:

```json
{
  "IccProfile": {
    "Header": { },
    "Tags": [ ]
  }
}
```

### Header

`Header` describes profile class, color spaces, creation time, rendering intent,
device attributes, illuminant, and optional iccMAX spectral ranges.

```json
"Header": {
  "ProfileVersion": "5.0",
  "ProfileDeviceClass": "mntr",
  "DataColourSpace": "RGB ",
  "PCS": "XYZ ",
  "CreationDateTime": "2024-01-15T10:30:00",
  "ProfileFileSignature": "acsp",
  "RenderingIntent": "Relative",
  "PCSIlluminant": [0.9642, 1.0, 0.8249],
  "ProfileCreator": "ICC "
}
```

Common signatures:

| Field | Common values |
|-------|---------------|
| `ProfileDeviceClass` | `scnr`, `mntr`, `prtr`, `link`, `spac`, `abst`, `nmcl`, `cenc` |
| `DataColourSpace` | `RGB `, `CMYK`, `XYZ `, `Lab ` |
| `PCS` | `XYZ `, `Lab `, spectral signatures for iccMAX |

### Tags

`Tags` is an ordered array. Each element is a single-key object whose key is the
ICC tag name and whose value contains tag metadata and `data`.

```json
"Tags": [
  {
    "redMatrixColumnTag": {
      "data": {
        "type": "XYZArrayType",
        "XYZ":  [0.4361, 0.2225, 0.0139]
      }
    }
  }
]
```

See [ICC JSON tag types](iccjson-tag-types.md) for text, curve, LUT, MPE,
structure, array, and signature examples.

**Shared tags** (where two tag signatures point to the same data) are written with a
`"sameAs"` field referencing the key of the first occurrence:

```json
{ "AToB1Tag": { "sameAs": "AToB0Tag" } }
```

**Private tags** use a generated key (`"PrivateTag_1"`, etc.) and carry a `"sig"` field
with the raw four-character signature:

```json
{ "PrivateTag_1": { "sig": "cust", "data": { "type": "PrivateType", ... } } }
```

---

## Common Tag Types

### Text Tags

#### `multiLocalizedUnicodeType` -- localised Unicode text

Used for `profileDescriptionTag` (desc), `copyrightTag`, and similar tags.

```json
{
  "profileDescriptionTag": {
    "data": {
      "type": "multiLocalizedUnicodeType",
      "localizedStrings": [
        { "language": "en", "country": "US", "text": "My sRGB Profile" }
      ]
    }
  }
}
```

#### `utf8TextType` -- simple UTF-8 string

```json
{
  "charTargetTag": {
    "data": {
      "type": "utf8Type",
      "text": "My target name"
    }
  }
}
```

#### `textType` -- ASCII text (ICC v2/v4)

```json
{
  "copyrightTag": {
    "data": {
      "type": "textType",
      "text": "Copyright 2024 My Company"
    }
  }
}
```

### Numeric Tags

#### `XYZType` -- one or more XYZ tristimulus values

Each XYZ value is a JSON array `[X, Y, Z]`. The `"XYZ"` field is an array of such triplets.

```json
{
  "mediaWhitePointTag": {
    "data": {
      "type": "XYZArrayType",
      "XYZ":  [0.9505, 1.0000, 1.0891]
    }
  }
}
```

#### `s15Fixed16ArrayType` / `u16Fixed16ArrayType` -- numeric arrays

```json
{
  "chromaticAdaptationTag": {
    "data": {
      "type":   "s15Fixed16ArrayType",
      "values": [ 1.0479, 0.0229, -0.0502,
                  0.0296, 0.9904, -0.0171,
                 -0.0092, 0.0151,  0.7519 ]
    }
  }
}
```

### Curve Tags

#### `curveType` -- tone-reproduction curve (TRC)

The `"curveType"` field selects one of three subtypes: `"identity"`, `"gamma"`, or `"table"`.

Identity (0-entry ICC no-op):
```json
{
  "redTRCTag": {
    "data": { "type": "curveType", "curveType": "identity" }
  }
}
```

Sampled identity (linear ramp with a specific number of entries - emitted instead of a full table when all entries match the ramp `i/(n-1)` within 16-bit quantisation tolerance):
```json
{
  "redTRCTag": {
    "data": { "type": "curveType", "curveType": "identity", "size": 256 }
  }
}
```

When parsing, a `"size"` of 2 or more reconstructs the linear ramp `m_Curve[i] = i/(size-1)`. When `"size"` is absent the 0-entry ICC identity is used.

Gamma:
```json
{
  "redTRCTag": {
    "data": { "type": "curveType", "curveType": "gamma", "gamma": 2.2 }
  }
}
```

Sampled table:
```json
{
  "redTRCTag": {
    "data": {
      "type":     "curveType",
      "curveType": "table",
      "table":    [0.0, 0.0031, 0.0145, 0.0331, ...]
    }
  }
}
```

#### `parametricCurveType` -- parametric TRC

```json
{
  "redTRCTag": {
    "data": {
      "type":         "parametricCurveType",
      "functionType": 3,
      "params":       [2.4, 0.9479, 0.0521, 0.0405, 0.0031]
    }
  }
}
```

`functionType` parameter counts:

| `functionType` | Formula                        | `params` count |
|----------------|--------------------------------|----------------|
| `0`            | `Y = X^gamma`                     | 1              |
| `1`            | `Y = (aX + b)^gamma`              | 3              |
| `2`            | `Y = (aX + b)^gamma + c`          | 4              |
| `3`            | sRGB-style (two-segment)       | 5              |
| `4`            | Full CIE 122-1996 (seven-param)| 7              |

#### `segmentedCurveType` -- piecewise segmented curve (iccMAX)

Segments cover the real line with `"-infinity"` / `"+infinity"` at the outermost boundaries.
Each later segment's `start` must equal the `end` of the segment before it. The
binary encoding stores one break-point between neighbouring segments and no
outer bounds (ICC.2-2023 11.2.2.4), so a curve with a gap, an overlap or a
finite outer bound is refused rather than stored as a different curve.
Segment types are `"FormulaSegment"` or `"SampledSegment"`.

```json
{
  "redTRCTag": {
    "data": {
      "type": "segmentedCurveType",
      "segments": [
        {
          "start": "-infinity",
          "end":   0.04045,
          "type":  "FormulaSegment",
          "functionType": 0,
          "parameters":   [1.0, 0.07739938, 0.0125, 0.0]
        },
        {
          "start": 0.04045,
          "end":   "+infinity",
          "type":  "FormulaSegment",
          "functionType": 0,
          "parameters":   [2.4, 0.94786562, 0.05213438, 0.0031308]
        }
      ]
    }
  }
}
```

Segment types:

| `type`            | Required fields               |
|-------------------|-------------------------------|
| `FormulaSegment`  | `functionType`, `parameters`  |
| `SampledSegment`  | `samples`                     |

A `FormulaSegment`'s `functionType` must be a JSON integer, and `parameters`
must hold exactly the count that type defines (ICC.2-2023 Table 111), all
finite numbers. Anything else is refused rather than zero-filled or truncated.

| `functionType` | `parameters` count |
|----------------|--------------------|
| `0`            | 4                  |
| `1`-`4`        | 5                  |
| `5`, `7`       | 6                  |
| `6`            | 7                  |

### Colorant Tags

#### `colorantTableType` - colorant names and PCS coordinates

The encoding of the `"pcs"` arrays is declared explicitly via a `"pcsEncoding"` field:

| `pcsEncoding` | `pcs` array contents |
|---------------|----------------------|
| `"Lab"` (default) | L\* (0-100), a\*, b\* (-128-127) - human-readable CIE Lab |
| `"XYZ"` | X, Y, Z floats (0-2 range) |
| `"16bit"` | Raw ICC U16 integers (0-65535) |

`ParseJson` defaults to `"Lab"` when the field is absent (backward compatible with files written before this field was added). A `pcsEncoding` that is present but is not one of the three strings above is refused.

`ToJson` chooses the encoding from the PCS of the profile that owns the tag
(ICC.1:2022 clause 10.5, Table 34): `"Lab"` for a Lab PCS, `"XYZ"` for an XYZ
PCS, and `"16bit"` for any other PCS or for a tag with no owning profile. The
Lab and XYZ forms round-trip every 16-bit value exactly.

The `"colorantTable"` array is required. Each colorant entry must be an object
with a string `"name"` and a `"pcs"` array containing exactly three numeric
values. This matches the three PCS coordinates encoded for every
`colorantTableType` entry by ICC.1. A document that breaks any of these rules is
refused rather than loaded with a default or zero-filled value.

```json
{
  "colorantTableTag": {
    "data": {
      "type": "colorantTableType",
      "pcsEncoding": "Lab",
      "colorantTable": [
        { "name": "Cyan",    "pcs": [55.11, -37.40,  -5.18] },
        { "name": "Magenta", "pcs": [48.24,  74.12, -49.52] },
        { "name": "Yellow",  "pcs": [89.02,  -5.68,  93.14] },
        { "name": "Black",   "pcs": [ 0.00,   0.00,   0.00] }
      ]
    }
  }
}
```

### Signature Tags

#### `signatureType`

```json
{
  "technologyTag": {
    "data": {
      "type":      "signatureType",
      "signature": "CRT "
    }
  }
}
```

### LUT Tags

#### `lutAtoBType` / `lutBtoAType` -- multi-stage LUT

MBB (Multidimensional Black Box) LUT curve arrays (`bCurves`, `mCurves`, `aCurves`) use curve objects with
`"type"` set to `"Curve"`, `"ParametricCurve"`, or `"SegmentedCurve"`.

Both CLUT data and sampled curve tables (`"curveType": "table"`) use a `"precision"` field
to indicate integer encoding, matching the behaviour of iccXML:

| `"precision"` | Data value range | Storage |
|---------------|-----------------|---------|
| `1`           | 0 - 255         | 8-bit   |
| `2`           | 0 - 65535       | 16-bit  |
| *(absent)*    | floating-point  | float   |

Named colour device coordinates (`"deviceCoords"`) are always 16-bit integers (0-65535).

```json
{
  "AToB0Tag": {
    "data": {
      "type":           "lutAtoBType",
      "inputChannels":  3,
      "outputChannels": 3,
      "bCurves": [
        { "type": "Curve", "curveType": "identity" },
        { "type": "Curve", "curveType": "identity" },
        { "type": "Curve", "curveType": "identity" }
      ],
      "matrix": {
        "e": [ 0.4361, 0.3851, 0.1431,
               0.2225, 0.7169, 0.0606,
               0.0139, 0.0971, 0.7141 ]
      },
      "mCurves": [
        { "type": "Curve", "curveType": "identity" },
        { "type": "Curve", "curveType": "identity" },
        { "type": "Curve", "curveType": "identity" }
      ],
      "clut": {
        "gridPoints": [9, 9, 9],
        "precision": 2,
        "data": [0, 0, 0,  128, 64, 32,  ...]
      },
      "aCurves": [
        { "type": "Curve", "curveType": "identity" },
        { "type": "Curve", "curveType": "identity" },
        { "type": "Curve", "curveType": "identity" }
      ]
    }
  }
}
```

MBB curve type values:

| `type`           | Subtype fields                              |
|------------------|---------------------------------------------|
| `Curve`          | `curveType` (`"identity"`, `"gamma"`, `"table"`), `size` (identity with entries), `gamma`, `table` |
| `ParametricCurve`| `functionType`, `params`                    |
| `SegmentedCurve` | `segments` array                            |

---

## Multi-Process Element (MPE) Tags

The JSON name `multiProcessElementType` denotes the ICC `mpet` tag type.
Its `elements` array preserves processing order. Each element is a flat
object with a `type`, `inputChannels` and `outputChannels`. ICC.1:2022
§10.16.1 and ICC.2:2023 §10.2.17 require at least one element. iccDEV
also reads an explicit empty list as an identity transform when the input
and output channel counts match.

```json
{
  "AToB1Tag": {
    "data": {
      "type":           "multiProcessElementType",
      "inputChannels":  3,
      "outputChannels": 3,
      "elements": [
        {
          "type":           "CurveSetElement",
          "inputChannels":  3,
          "outputChannels": 3,
          "curves": [ ... ]
        },
        {
          "type":           "MatrixElement",
          "inputChannels":  3,
          "outputChannels": 3,
          "matrix": [0.4361, 0.3851, 0.1431,
                     0.2225, 0.7169, 0.0606,
                     0.0139, 0.0971, 0.7141],
          "constants": [0.0, 0.0, 0.0]
        }
      ]
    }
  }
}
```

### MPE Element Types

| `type`                       | Purpose                                         |
|------------------------------|-------------------------------------------------|
| `CurveSetElement`            | Per-channel independent curves                  |
| `MatrixElement`              | Linear matrix with optional additive constants  |
| `CLutElement`                | N-dimensional colour lookup table               |
| `ExtCLutElement`             | CLUT with explicit storage type                 |
| `BAcsElement` / `EAcsElement`| Auxiliary colour space conversion bookends      |
| `CalculatorElement`          | Programmable calculator (iccMAX)                |
| `XYZToJabElement`            | CIECAM02 forward conversion                     |
| `JabToXYZElement`            | CIECAM02 inverse conversion                     |
| `TintArrayElement`           | Linear interpolation from one tint to multiple outputs |
| `EmissionMatrixElement`      | Spectral-to-colorimetric matrix                 |
| `EmissionCLutElement`        | Spectral CLUT                                   |
| `EmissionObserverElement`    | Observer spectral weighting                     |

### CurveSetElement Curves

Each entry in `"curves"` is a curve object with a `"type"` field:

| `type`                  | Fields                                                 |
|-------------------------|--------------------------------------------------------|
| `SegmentedCurve`        | `segments` array (same format as `segmentedCurveType`) |
| `SingleSampledCurve`    | `firstEntry`, `lastEntry`, `samples`, `extensionType`  |
| `SampledCalculatorCurve`| `firstEntry`, `lastEntry`, `desiredSize`, `extensionType`, `calculator` |
| `DuplicateCurve`        | `index` -- source channel index (integer)               |

For a sampled calculator curve, the embedded calculator takes one input
and produces one output. The recommended sample count is at least two.
Outside the range, `extensionType` selects clipping (0) or linear
extrapolation (1) under ICC.2:2023 §11.2.2.3.

```json
"curves": [
  {
    "type": "SegmentedCurve",
    "segments": [
      {
        "start": "-infinity", "end": "+infinity",
        "type": "FormulaSegment",
        "functionType": 0,
        "parameters": [1.0, 0.5, 0.0, 0.0]
      }
    ]
  },
  { "type": "DuplicateCurve", "index": 0 },
  { "type": "DuplicateCurve", "index": 0 }
]
```

---

## Complete Profile Examples

### Simple Matrix/TRC Display Profile

```json
{
  "IccProfile": {
    "Header": {
      "ProfileVersion": "4.3",
      "ProfileDeviceClass": "mntr",
      "DataColourSpace": "RGB ",
      "PCS": "XYZ ",
      "ProfileFileSignature": "acsp",
      "RenderingIntent": "Relative",
      "PCSIlluminant": [0.9642, 1.0, 0.8249],
      "ProfileCreator": "ICC "
    },
    "Tags": [
      {
        "profileDescriptionTag": {
          "data": {
            "type": "multiLocalizedUnicodeType",
            "Localized": [
              {"Language": "en", "Country": "US", "Text": "Example RGB profile"}
            ]
          }
        }
      },
      {
        "copyrightTag": {
          "data": { "type": "textType", "text": "Public Domain" }
        }
      },
      {
        "mediaWhitePointTag": {
          "data": { "type": "XYZArrayType", "XYZ": [0.9505, 1.0000, 1.0891] }
        }
      },
      {
        "redMatrixColumnTag": {
          "data": { "type": "XYZArrayType", "XYZ": [0.4361, 0.2225, 0.0139] }
        }
      },
      {
        "greenMatrixColumnTag": {
          "data": { "type": "XYZArrayType", "XYZ": [0.3851, 0.7169, 0.0971] }
        }
      },
      {
        "blueMatrixColumnTag": {
          "data": { "type": "XYZArrayType", "XYZ": [0.1431, 0.0606, 0.7141] }
        }
      },
      {
        "redTRCTag": {
          "data": {
            "type": "parametricCurveType",
            "functionType": 3,
            "params": [2.4, 0.9479, 0.0521, 0.0405, 0.0031]
          }
        }
      },
      { "greenTRCTag": { "sameAs": "redTRCTag" } },
      { "blueTRCTag":  { "sameAs": "redTRCTag" } }
    ]
  }
}
```

### Minimal Encoding-Class Profile

Encoding profiles declare a colour space encoding without transformation data.

```json
{
  "IccProfile": {
    "Header": {
      "ProfileVersion":     "5.0",
      "ProfileDeviceClass": "cenc",
      "DataColourSpace":    "RGB ",
      "PCS":                "XYZ ",
      "CreationDateTime":   "2024-01-15T00:00:00",
      "ProfileFileSignature": "acsp",
      "RenderingIntent":    "Perceptual",
      "PCSIlluminant": [0.9642, 1.0, 0.8249]
    },
    "Tags": [
      {
        "referenceNameTag": {
          "data": { "type": "utf8Type", "text": "sRGB" }
        }
      }
    ]
  }
}
```

## Minimal iccMAX Profile Example

```json
{
  "IccProfile": {
    "Header": {
      "ProfileVersion":     "5.0",
      "ProfileDeviceClass": "spac",
      "DataColourSpace":    "RGB ",
      "PCS":                "XYZ ",
      "CreationDateTime":   "2024-01-15T00:00:00",
      "ProfileFileSignature": "acsp",
      "PrimaryPlatform":    "MSFT",
      "CMMFlags": { "EmbeddedInFile": false, "UseWithEmbeddedDataOnly": false },
      "DeviceAttributes": {
        "ReflectiveOrTransparency": "reflective",
        "GlossyOrMatte": "glossy",
        "MediaPolarity": "positive",
        "MediaColour": "colour"
      },
      "RenderingIntent": "Relative",
      "PCSIlluminant": [0.9642, 1.0, 0.8249]
    },
    "Tags": [
      {
        "profileDescriptionTag": {
          "data": {
            "type": "multiLocalizedUnicodeType",
            "localizedStrings": [
              { "language": "en", "country": "US", "text": "Example iccMAX Profile" }
            ]
          }
        }
      },
      {
        "AToB1Tag": {
          "data": {
            "type":           "multiProcessElementType",
            "inputChannels":  3,
            "outputChannels": 3,
            "elements": [
              {
                "type":           "CurveSetElement",
                "inputChannels":  3,
                "outputChannels": 3,
                "curves": [
                  {
                    "type": "SegmentedCurve",
                    "segments": [
                      {
                        "start": "-infinity", "end": 0.04045,
                        "type": "FormulaSegment",
                        "functionType": 0,
                        "parameters": [1.0, 0.07739938, 0.0125, 0.0]
                      },
                      {
                        "start": 0.04045, "end": "+infinity",
                        "type": "FormulaSegment",
                        "functionType": 0,
                        "parameters": [2.4, 0.94786562, 0.05213438, 0.0031308]
                      }
                    ]
                  },
                  { "type": "DuplicateCurve", "index": 0 },
                  { "type": "DuplicateCurve", "index": 0 }
                ]
              },
              {
                "type":           "MatrixElement",
                "inputChannels":  3,
                "outputChannels": 3,
                "matrix": [
                  0.4361, 0.3851, 0.1431,
                  0.2225, 0.7169, 0.0606,
                  0.0139, 0.0971, 0.7141
                ],
                "constants": [0.0, 0.0, 0.0]
              }
            ]
          }
        }
      }
    ]
  }
}
```

---

## Tag Structures (`tagStructType`)

The required `memberTags` array contains one object per member. Each object
maps a member name to its typed data or a `sameAs` reference to an earlier
member. ICC.2:2023 §10.2.24 allows distinct member signatures to share
the same data. This excerpt from `Testing/Encoding/ISO22028-Encoded-sRGB.xml`
shows the blue primary as two float32 chromaticities, x and y. The implied
z is `1 - x - y` (ICC.2:2023 §12.2.3.2.1).

```json
{
  "colorEncodingParamsTag": {
    "data": {
      "type":          "tagStructType",
      "structureType": "colorEncodingParamsStructure",
      "memberTags": [
        {
          "ceptBluePrimaryXYZMbr": {
            "type": "float32ArrayType",
            "values": [0.15000000596046448, 0.05999999865889549]
          }
        }
      ]
    }
  }
}
```

---

## Tag Arrays (`tagArrayType`)

`arrayType` identifies the array. The required `arrayTags` list preserves
element order. ICC.2:2023 §10.2.23, Table 72 places the array identifier
at bytes 8–11 and the element count at bytes 12–15. Each position occupies
eight bytes starting at byte 16. Populated elements share a tag type.

For example, `Testing/Named/NamedColorSilverOverGray.json` uses
`namedColorTag` (`nmcl`) with a `namedColorArray` (`ncol`). The first element
is a `tintZeroStructure` (`tnt0`). Subsequent elements are
`namedColorStructure` (`nmcl`) entries (ICC.2:2023, 9.2.104 and 13.2.1).

iccDEV represents an empty binary position (offset and size both zero) as
`{"type": null}`. The object must contain only that field. A missing type
or a null type with a payload is an error. Preserving the position does
not imply that the profile conforms to the rules for its array type.

---

## Signatures

Signature fields appear in the profile header and in several tag types.
Private structs use `structureSignature` and private arrays use
`arraySignature`. In both fields, `""` represents zero and `"NULL"`
represents the four literal bytes `4E 55 4C 4C`.

ICC.1:2022 and ICC.2:2023 §10.1 require the reserved word at bytes 4–7
of each tag to be zero. iccDEV can retain nonzero words from an existing
profile for inspection. JSON schema validation alone does not establish
ICC conformance.

| Format        | Example      | Meaning                                    |
|---------------|--------------|--------------------------------------------|
| Empty string  | ""           | Zero / unset signature                     |
| 4 characters  | "RGB "       | Direct four-character code (space-padded)  |
| 6 characters  | "rs0024"     | Two-char prefix + 4 hex digits             |
| 8 hex digits, optional trailing `h` | "414EB852h" | Full signature as hex |

---

## Tips and Common Mistakes

- **Always include the `"IccProfile"` wrapper** -- the top-level key is `"IccProfile"`,
  not `"Header"` or `"Tags"` directly.
- **XYZ values are arrays, not objects** -- write `[0.95, 1.0, 1.09]` not
  `{ "X": 0.95, "Y": 1.0, "Z": 1.09 }`.
- **`"type"` is always required** on `data` objects, MPE elements, curve-set curves,
  MBB curves, and struct member tags. Missing `"type"` is the most common parse error.
- **`curveType` tag needs the subtype** -- a curveType tag requires both `"type": "curveType"`
  (the ICC tag type) and `"curveType": "gamma"` (the subtype selector).
- **MBB curve types are `"Curve"`, `"ParametricCurve"`, `"SegmentedCurve"`** -- not
  `"curveType"` / `"parametricCurveType"` / `"segmentedCurveType"`.
- **Segment types are PascalCase** -- `"FormulaSegment"` and `"SampledSegment"`,
  not `"formulaSegment"` / `"sampledSegment"`.
- **`parametricCurveType` uses `"params"`** -- not `"Parameters"` or `"parameters"`.
- **Segment boundaries must be contiguous** -- segments must form a non-overlapping
  cover of the real line. Use `"-infinity"` / `"+infinity"` for the outermost ends.
- **`sameAs` must come after the original** -- the referenced tag key must appear
  earlier in the `Tags` array.
- **Validation before use** -- always run `IccDumpProfile` after building a profile
  with `IccFromJson` to catch structural issues before the profile is deployed.
- **Round-trip inspection** -- convert an existing reference profile with `IccToJson`
  first to see the expected JSON structure for a given profile class.

---

## Integration examples

### Standalone C++ example

The <a href="https://github.com/InternationalColorConsortium/iccDEV/tree/master/examples/hello-iccdev">examples/hello-iccdev/</a> directory contains a
minimal standalone project that links IccProfLib2, IccXML2, and IccJSON2. When
built with `USE_ICCJSON=1` it demonstrates JSON round-tripping via the
`CIccProfileJson::ToJson()` and `ParseJson()` APIs, factory registration, and
library version reporting. See the
[`examples/hello-iccdev` README](https://github.com/InternationalColorConsortium/iccDEV/blob/master/examples/hello-iccdev/README.md)
for build instructions.

### IIS ISAPI server-side integration

The Windows IIS ISAPI sample at
<a href="https://github.com/InternationalColorConsortium/iccDEV/tree/master/Tools/Winnt/IccIisIsapi/">Tools/Winnt/IccIisIsapi/</a>
conditionally invokes `iccToJson` and `iccFromJson` as part of its tool pipeline
when IccJSON is built.
Uploaded ICC profiles are converted to JSON for inspection, and XML-originated
profiles are also exported to JSON. See
<a href="https://github.com/InternationalColorConsortium/iccDEV/blob/master/Tools/Winnt/IccIisIsapi/api.md">api.md</a>
for the HTTP endpoint reference.
