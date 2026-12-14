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

## See Also

- [CLI tool reference](../../../docs/tools-cli-reference.md)
- [Testing profiles](https://github.com/InternationalColorConsortium/iccDEV/blob/master/Testing/README.md)
