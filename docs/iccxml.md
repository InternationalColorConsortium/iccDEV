# IccXML Library

IccXML converts ICC profiles and their tags between the binary profile format
and XML. It supports ICC.1 and ICC.2/iccMAX profiles through the `IccXML2`
library target and the `iccToXml` and `iccFromXml` command-line tools.

## Specification Scope

The normative profile requirements come from
[ICC.1:2022](https://www.color.org/specification/ICC.1-2022-05.pdf) and
[ICC.2:2023](https://www.color.org/specification/ICC.2-2023.pdf). A supporting
archive of these specifications, errata, and related ICC technical material is
[cross-referenced here](https://github.com/xsscx/research/tree/main/docs/iccDEV/specifications).

IccXML represents profile headers, tag tables, tags, and multi-process elements;
it does not replace the binary profile conformance rules in those specifications.
Schema validation and an XML/binary round trip establish serialization evidence,
not complete ICC conformance by themselves. In particular, ICC.2 spectral PCS,
bi-spectral PCS, and MCS profiles must preserve the header relationships and
required payloads described in ICC.2 clauses 6.3, 6.4, 7.2, and the applicable
class and tag clauses. Use the specification QA workflow linked below for those
profiles.

## Build and Link

IccXML is enabled by default and requires LibXml2. Build it with the main
iccDEV CMake project:

```sh
cmake -S Build/Cmake -B build -DENABLE_ICCXML=ON
cmake --build build --target IccXML2 iccToXml iccFromXml
```

Installed CMake consumers should link the exported target:

```cmake
find_package(RefIccMAX CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE RefIccMAX::IccXML2)
```

See [Build](build.md) for complete build and installation options.

## API and Tools

- \ref IccProfileXml.h provides `CIccProfileXml` for loading and serializing
  complete profiles.
- \ref IccTagXml.h and \ref IccMpeXml.h provide XML implementations for tags
  and multi-process elements.
- [iccToXml](../IccXML/CmdLine/IccToXml/Readme.md) converts a binary profile to
  XML.
- [iccFromXml](../IccXML/CmdLine/IccFromXml/Readme.md) converts XML to a binary
  profile and can validate the XML with a RELAX NG schema.

If a struct member or array element cannot be serialized, `iccToXml` exits
with an error before opening the destination. `ArrayTags` has no marker for
an empty slot, so the exporter reports its index and stops to preserve the
positions of later elements. An individual top-level tag can still be
skipped with a diagnostic and an XML comment.

For types without a named wrapper, `iccToXml` writes `ArraySignature` beside
`ArrayTags` or `StructureSignature` beside `MemberTags`. Named wrappers such
as `namedColorArray` for the `ncol` array remain unchanged.

`iccFromXml` also reads the older `privateArray` and `privateStruct`
wrappers with a `StructSignature` attribute. This preserves the entries
present in an older export. Members omitted by an earlier writer cannot
be recovered from that XML.
