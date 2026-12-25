# Testing Directory

## Generate ICC Profiles

From `Testing/`, run `./CreateAllProfiles.sh` on Unix or `CreateAllProfiles.bat`
on Windows. Both scripts use `iccFromXml` to create ICC profiles from selected
XML files. Use the `clean` option to remove generated profiles.

## Profile Directory Reference

- [`BadTests`](BadTests) contains deliberately malformed ICC, XML, and JSON files.
- [`Calc`](Calc) demonstrates how to model cameras, projectors, and color spaces using the Calculator MultiProcessElement.
- [`CalcTest`](CalcTest) contains two XML examples of calculator operations and a set of invalid calculator profiles.
- [`CLUT`](CLUT) contains profiles with 3D lookup tables (8, 9, 11, 14, and 15 output channels) and multichannel colorant tables.
- [`CMYK-3DLUTs`](CMYK-3DLUTs) demonstrates how to combine several 3D lookup tables in a CMYK profile using the calculator.
- [`Display`](Display) contains colorimetric and spectral display profiles. The four `sRGB_D65_*` examples retain the original 0.0405 curve breakpoint to preserve the generated profiles (#2804).
- [`Encoding`](Encoding) contains three-channel encoding-class profiles, including name-only and fully specified variants.
- [`Format`](Format) shows how to represent ICC tags in XML and JSON, including localized text, numeric arrays, and response curves.
- [`HDR`](HDR) contains BT.2100 HLG and PQ scene and display profiles for full and narrow ranges, plus scene-to-display links.
- [`hybrid`](hybrid) demonstrates how to embed an iccMAX profile in an ICC v4 profile and includes overprint examples.
- [`ICS`](ICS) contains profile chains for Lab, XYZ, spectral reflectance, and Rec.2100 HLG encodings.
- [`mcs`](mcs) contains Material Connection Space profiles for channel selection, linking, and overprint previews with CMYK and spot colors.
- [`Named`](Named) contains named-color profiles with tints, spectral reflectance, fluorescence, and sparse notation.
- [`Overprint`](Overprint) contains a 17-channel profile that simulates overprinting CMYK and 13 spot colors.
- [`PCC`](PCC) contains profiles that define Profile Connection Conditions for different observers and illuminants.
- [`SpecRef`](SpecRef) contains profiles that convert and manipulate spectral reflectance, including six-channel abridged spectral encodings.
- [`Spectral`](Spectral) contains spectral TIFF images and a grayscale bispectral input profile in `bispectral/`.
- [`V2`](V2) contains ICC v2 gray, RGB, and CMYK profiles with a Lab or XYZ PCS.
