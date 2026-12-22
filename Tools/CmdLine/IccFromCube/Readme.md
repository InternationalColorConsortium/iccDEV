# IccFromCube

`iccFromCube` converts a `.cube` 3D LUT into an ICC.2 DeviceLink profile for
ICC-managed workflows.

The reader accepts the Adobe Cube LUT Specification 1.0 `DOMAIN_MIN` and
`DOMAIN_MAX` keywords and the legacy `LUT_3D_INPUT_RANGE` extension. Standard
Cube rows vary red fastest, then green, then blue. ICC CLUT entries vary
blue fastest. The reader accepts spaces and tabs between fields and an
optional leading sign on numeric rows. Each ICC grid count occupies one
byte, so the reader accepts 2 through 255 points per axis.
The legacy keyword requires two endpoints. After conversion to 32-bit floats,
each channel must have a positive finite span. The generated ICC.2 curves
preserve non-default bounds, including values close to the 0-to-1 domain.
Values are rounded to the nearest ICC.2 `float32Number`, so values too small
for 32-bit floats become a subnormal or signed zero. Bounds that round to the
same value fail the span check. NaN, infinite, and out-of-range entries are
rejected.
The DaVinci Resolve `LUT_IN_VIDEO_RANGE` and `LUT_OUT_VIDEO_RANGE` extensions
require video-range scaling that this tool does not implement. They are
rejected explicitly instead of being accepted and silently ignored.

## Usage

From the repository root, convert the sample cube to a DeviceLink:

```sh
iccFromCube .github/ci/test-data/issue-3145-3147-domain-order.cube rgb-link.icc
```

The sample declares `LUT_3D_INPUT_RANGE 0.125 0.875`. The DeviceLink stores
those bounds in its input curves. A cube with the default range of 0 to 1 on
every channel uses the CLUT directly.

## See Also

- [CLI tool reference](../../../docs/tools-cli-reference.md)
- [IccApplyToLink](../IccApplyToLink/Readme.md)
