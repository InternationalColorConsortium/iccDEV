# hello-iccdev

Minimal standalone example that links **IccProfLib2** and **IccXML2** from the
[iccDEV](https://github.com/InternationalColorConsortium/iccDEV) project
(RefIccMAX -- the ICC reference implementation).

When **IccJSON2** (and nlohmann-json) is available, the example also
demonstrates JSON serialization via `CIccProfileJson::ToJson()`.

## What It Does

1. Prints the IccProfLib, IccLibXML, and IccLibJSON library version strings
2. Creates a bare RGB display-profile header with Lab PCS
3. Serializes the profile header to XML via `CIccProfileXml::ToXml()`
4. Serializes the profile header to JSON via `CIccProfileJson::ToJson()` (when IccJSON2 is linked)
5. Prints a greeting: **Hello, iccDEV!**

## Prerequisites

| Requirement | Minimum Version |
|-------------|-----------------|
| C++ compiler | C++17 support: GCC 11+, Clang 10+, or MSVC 19.30+ (recommended: GCC 15 / Clang 14 / MSVC 19.40 to match upstream CI) |
| CMake | 3.16 or later |
| vcpkg paths | vcpkg installed; Ninja installed for the Unix command |

The Windows commands use `cmd.exe`. Make `vcpkg` and `cmake` available on
`PATH`, and replace `C:\path\to\vcpkg` with the installed vcpkg directory.

## Windows vcpkg

```bat
git clone https://github.com/InternationalColorConsortium/iccDEV.git
cd iccDEV\examples\hello-iccdev
vcpkg install --overlay-ports=..\..\ports
cmake -S . -B build-vcpkg-verify -G "Visual Studio 17 2022" -A x64 ^
  "-DCMAKE_TOOLCHAIN_FILE=C:\path\to\vcpkg\scripts\buildsystems\vcpkg.cmake"
cmake --build build-vcpkg-verify --config Release
build-vcpkg-verify\Release\hello-iccdev.exe
```

## Unix vcpkg

```bash
git clone https://github.com/microsoft/vcpkg.git
./vcpkg/bootstrap-vcpkg.sh --disableMetrics
git clone https://github.com/InternationalColorConsortium/iccDEV.git
cd iccDEV/examples/hello-iccdev
../../../vcpkg/vcpkg install --overlay-ports=../../ports
cmake -S . -B build-vcpkg-verify -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=../../../vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build build-vcpkg-verify
./build-vcpkg-verify/hello-iccdev
```

### CMake

```bash
git clone https://github.com/InternationalColorConsortium/iccDEV.git
cd iccDEV
cmake -B unix -S Build/Cmake/
cmake --build unix
cd examples/hello-iccdev
cmake -S . -B unix -DICCDEV_ROOT="$PWD/../.." -DICCDEV_BUILD_DIR="$PWD/../../unix"
cmake --build unix
./unix/hello-iccdev
```

### Sample output with IccJSON2

```
IccProfLib version: <version>
IccLibXML  version: <version>
IccLibJSON version: <version>
Profile spec ver:  4.00

XML serialization OK (<byte count> bytes)
<?xml version="1.0" encoding="UTF-8"?>
<IccProfile>
  <Header>
    <PreferredCMMType>ICCD</PreferredCMMType>
    <ProfileVersion>4.00</ProfileVersion>
  ... (truncated)

JSON serialization OK (<byte count> bytes)
{
  "IccProfile": {
    "Tags": [],
    "Header": {
      "PCSIlluminant": [
  ... (truncated)

Hello, iccDEV!
```

Without IccJSON2, the version line says `(not linked)` and the JSON section
is omitted. Version strings and byte counts vary by build.
