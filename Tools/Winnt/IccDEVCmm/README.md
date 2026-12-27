# IccDEVCmm

`IccDEVCmm.dll` is the iccDEV Windows Image Color Management (ICM) color
management module. It exports the legacy Windows CMM entry points from
`Icm.h`, including `CMGetInfo`, `CMIsProfileValid`,
`CMCreateMultiProfileTransform`, `CMTranslateColors`, and
`CMDeleteTransform`.

The CMM identifier is `ICCD` (`0x49434344`).

The CMM supports up to 1,024 live transforms. It synchronizes handle creation,
lookup, and deletion, and serializes CMM work on each transform. Progress
callbacks run without that transform lock so callbacks on independent
transforms can cross-call without deadlocking. An in-flight translation keeps
its transform alive if a progress callback deletes the handle.
Windows ICM retains only a 16-bit CMM handle, so identifiers rotate through
256–65,535 and can eventually be reused after 65,280 allocations. Callers must
not use a handle after deleting it.

## Build

Configure and build the Windows CMake tree with tools enabled:

```powershell
$env:VCPKG_ROOT = 'C:\path\to\vcpkg'
cmake --preset vs2022-x64 -S Build\Cmake -B build -DENABLE_TOOLS=ON
cmake --build build --config Debug --target RefIccMAX
```

The `vs2022-clangcl-x64` preset also builds this target. The unified Windows
runtime layout writes the Debug DLL to:

```text
build\bin\Debug\IccDEVCmm.dll
```

The manual `ci-latest-release` workflow builds and smoke-tests the Release DLL.
Its Windows archive places `IccDEVCmm.dll` at the bundle root for runtime
loading and under `IccDEVCmm/` with this README.

## CMake runtime install and uninstall

Build all Release runtime targets before installing the `runtime` component.
Use an isolated prefix so the install manifest can be checked before removal:

```powershell
cmake --build build --config Release
$prefix = Join-Path (Get-Location).Path 'out\iccdev-cmm-install'
cmake --install build --config Release --component runtime --prefix $prefix
```

The install includes `bin\IccDEVCmm.dll`, `IccProfLib2.dll`, the required
runtime DLLs, this README, and `share\doc\RefIccMAX\TOOL-CATALOG.md`. For a
shared Windows vcpkg triplet, the CMM install selects the DLL matching the
zlib import library. With zlib 1.4 this is `libz.dll` (`libzd.dll` for Debug).
Older exports use `z.dll` or `zd.dll`. The installer includes its license at
`share\doc\RefIccMAX\licenses\zlib.txt`, even when IIS tools are disabled.
The commands here use the default `bin` install directory.

Before uninstalling, reinstall to the same prefix to refresh
`build\install_manifest_runtime.txt`. CPack or another install can replace that
build-tree manifest. Check that every manifest path is within the intended
prefix, then remove only the recorded runtime files:

```powershell
cmake --install build --config Release --component runtime --prefix $prefix
$prefix = [IO.Path]::GetFullPath($prefix).TrimEnd('\')
$installed = @(Get-Content -LiteralPath 'build\install_manifest_runtime.txt' |
  ForEach-Object { [IO.Path]::GetFullPath($_.Replace('/', '\')) })
if (-not $installed.Count -or @($installed | Where-Object {
  -not $_.StartsWith("$prefix\", [StringComparison]::OrdinalIgnoreCase)
}).Count) { throw 'Runtime install manifest is outside the intended prefix' }
cmake --build build --config Release --target uninstall-runtime
```

`uninstall-runtime` removes manifest-listed files; empty directories may remain.
It does not change Windows CMM registration.

## File-stage use and removal

The Windows release archive places `IccDEVCmm.dll` beside `IccProfLib2.dll`
and the other runtime DLLs at the archive root. Use that root DLL path for
direct loading or registration so its dependencies are beside it. A separate
`IccDEVCmm/` folder contains another copy of the CMM DLL and this README; that
copy needs the same dependencies on the process DLL search path.

For direct loading or registration, keep the archive-root DLLs together
so the CMM can resolve its runtime dependencies.

## Optional Windows registration and host selection

To exercise Windows ICM dispatch, first copy the archive-root DLLs together to
a stable directory and keep them there until after unregistering. The process
calling `RegisterCMMW` and every later ICM host process must be able to resolve
`IccProfLib2.dll`, the matching zlib DLL, and other runtime dependencies. CMake install and
CPack do not configure a system-wide DLL search path. Adding the package `bin`
directory with `SetDllDirectoryW` affects only the calling process.

Run a program with administrator privileges that registers the CMM using the
absolute path to that directory's `IccDEVCmm.dll`:

```cpp
if (!RegisterCMMW(NULL, 0x49434344,
                  L"C:\\path\\to\\stable-directory\\IccDEVCmm.dll")) {
    // Report GetLastError() and stop.
}
```

Then call `SelectCMM(0x49434344)` and exercise normal ICM APIs such as
`CreateMultiProfileTransform`, `GetCMMInfo`, `TranslateColors`, and
`DeleteColorTransform`. Local Windows QA confirmed this path with the package
`bin` directory on the test process's DLL search path. A clean child process
without that directory failed `SelectCMM` with `ERROR_INVALID_CMM` (2010), so
registration alone does not make the archive usable by arbitrary host processes.

Run the unregister call with administrator privileges before deleting the DLL
or its dependencies:

```cpp
if (!UnregisterCMMW(NULL, 0x49434344)) {
    // Report GetLastError() and stop.
}
```

Then remove only files you copied for this test. The direct smoke helper above
does not register or unregister a CMM.

## Runtime dependencies

The process loading `IccDEVCmm.dll` must be able to find `IccProfLib2.dll`
(or `IccProfLib2d.dll` for Debug), its vcpkg runtime DLLs, the matching MSVC
runtime, and Windows `mscms.dll`. Debug builds also require the MSVC Debug CRT.

Put the required runtime directories on `PATH` for the host process.
