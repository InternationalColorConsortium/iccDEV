# IccFromCube

`iccFromCube` converts a `.cube` 3D LUT into an ICC.2 DeviceLink profile for
ICC-managed workflows.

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
