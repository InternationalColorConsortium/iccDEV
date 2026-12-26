# IccRoundTrip

`iccRoundTrip` evaluates round-trip colorimetric behavior for rendering intents
in a profile.

## Usage

Run without arguments to print the current command syntax and supported options:

```sh
iccRoundTrip
```

## Forward-only input profiles

[ICC.1:2022 §8.3.2](https://www.color.org/specifications/ICC.1-2022-05.pdf)
requires `A2B0` for a LUT-based Input profile and permits the reverse
tags to be absent. If evaluation fails for lack of a reverse transform,
`iccRoundTrip` identifies the missing PCS-to-device direction and exits 1.
No colour difference can be calculated for this case. A working matrix/TRC
inverse still permits evaluation.

## See Also

- [CLI tool reference](../../../docs/tools-cli-reference.md)
- [Testing profiles](https://github.com/InternationalColorConsortium/iccDEV/blob/master/Testing/README.md)
