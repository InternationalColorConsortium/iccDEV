# ios-benchapply

Proof-of-concept iOS/iPadOS app that runs the `iccBenchApply` apply-path
benchmark primitives on device hardware. Manual-review artifact: no CTest
registration and no CI gate. Build and run by hand, then review on device.

## What it does

The app uses the desktop `BenchTimer.h` primitives to time `Apply` and hash
the output float bytes. Standard runs use three timed repeats per row.

| Case | Pixels | Seed | Threads | Required checksum |
| --- | ---: | ---: | ---: | --- |
| Matrix/curve, `sRGB_D65_MAT.icc` to itself, relative colorimetric | 65,536 | 20260907 | 1 | `0x97803a50` |
| RGB to 8CLR DeviceLink, perceptual, trilinear | 1,048,576 | 20260820 | 1 and 4 | `0xa6eced7f` on both |

Quick and Large change the matrix pixel count and the repeat count for
all rows. Only Standard checks the matrix hash. The CLUT always uses the
same input as desktop `iccBenchApply` and checks both the single-threaded
CMM and `CIccThreadedCmm`. A mismatch fails the run.

The helper builds the macOS `iccFromXml` target in `out/ios-benchapply-host`
using host libxml2. It converts `Testing/CLUT/avx2-3d-8-output.xml` into
the app build directory and bundles the result. This keeps the table in
one tracked fixture and the iOS core free of XML dependencies.

## Quick start from a fresh clone

From the directory where you want the checkout, clone the repository and run
the helper from its root. It builds the matching `apple-ios-*-core` static
library, configures the Xcode app, and builds the app bundle.

```bash
git clone https://github.com/InternationalColorConsortium/iccDEV.git
cd iccDEV
examples/ios-benchapply/build-ios.sh simulator --open
```

Use a booted simulator for a terminal smoke run:

```bash
examples/ios-benchapply/build-ios.sh simulator --run-tests
```

Use an unlocked, paired iPhone or iPad for a physical-device build. Set
`TEAM_ID` and `DEVICE_ID` from Xcode and `xcrun devicectl list devices`.
Set `BUNDLE_ID` if your Apple development team requires a custom app bundle
identifier. The helper rejects placeholder signing values before building so a
mistyped local session does not waste a full device build. Unsigned simulator
runs ignore a globally exported placeholder `BUNDLE_ID` and use the default
bundle ID instead.

```bash
TEAM_ID="$TEAM_ID" examples/ios-benchapply/build-ios.sh device --open
TEAM_ID="$TEAM_ID" DEVICE_ID="$DEVICE_ID" \
  examples/ios-benchapply/build-ios.sh device --launch
```

## Compare NEON on an iPhone or iPad

`APPLE_NEON` defaults to `OFF`. Set it to `ON` for the arm64 iOS device or
simulator. The helper configures the core with `ICCDEV_ENABLE_APPLE_NEON`
and appends `-neon` to both build directories for ON builds.

```bash
APPLE_NEON=OFF TEAM_ID="$TEAM_ID" DEVICE_ID="$DEVICE_ID" \
  examples/ios-benchapply/build-ios.sh device --run-tests
APPLE_NEON=ON TEAM_ID="$TEAM_ID" DEVICE_ID="$DEVICE_ID" \
  examples/ios-benchapply/build-ios.sh device --run-tests
```

The screen and `Documents/bench-results.json` identify the core setting
(`appleNeon`). The original top-level timing and checksum fields describe
the matrix case. `clut` and `clutThreaded` hold the one- and four-thread
results. The top-level `passed` covers all enabled rows.

### Device measurements

Release, AppleClang 21, iOS and iPadOS 27.3.1. Each device ran five
alternating OFF/ON pairs with Standard selected. Values are the median
of the five launch medians in Mpx/s, with the full range in parentheses.
All launches, including the first pair, matched the checksums above.

| Device | Case | NEON OFF | NEON ON | ON / OFF |
| --- | --- | ---: | ---: | ---: |
| iPhone 16 Pro Max (A18 Pro) | Matrix | 15.172 (15.001-16.107) | 15.429 (15.352-15.792) | 1.02x |
| A18 Pro | CLUT, 1 thread | 56.087 (55.192-56.728) | 122.055 (116.386-124.445) | 2.18x |
| A18 Pro | CLUT, 4 threads | 115.757 (110.076-131.645) | 255.904 (242.219-264.761) | 2.21x |
| iPad Pro 13-inch (M4) | Matrix | 15.583 (14.303-16.038) | 15.722 (15.103-15.814) | 1.01x |
| M4 | CLUT, 1 thread | 59.759 (59.017-60.435) | 123.699 (120.807-128.007) | 2.07x |
| M4 | CLUT, 4 threads | 210.183 (208.435-216.454) | 366.070 (345.286-370.260) | 1.74x |

The matrix case bypasses CLUT interpolation. Use it as a control. Timing
varies with device load and temperature.

## Build and run on an iPhone or iPad

Use an unlocked, paired device with Developer Mode enabled and an Apple
Development signing identity in Xcode. Set your team ID and device identifier
from `xcrun devicectl list devices`. Do not commit signing credentials,
provisioning profiles, device identifiers, generated Xcode projects, or build
outputs. Override the default `org.color.iccdev.BenchApplyPOC` bundle ID with
`BUNDLE_ID` when using the helper script, or
`-DICCDEV_BENCHAPPLY_BUNDLE_IDENTIFIER=...` when configuring CMake directly.
Do not export placeholder values; use values that Xcode can sign for the
selected device.

The manual CMake commands below and in the simulator section build the
matrix case alone in a fresh tree. To include the CLUT, pass
`-DICCDEV_BENCHAPPLY_CLUT_PROFILE=/absolute/path/to/eight.icc` to the app
configure after converting the tracked XML with the host tool. Set the
cache entry to an empty string to clear it. An unset profile reports a
skip. A configured profile missing from the bundle fails the run.

```bash
bundle_id="${BUNDLE_ID:-org.color.iccdev.BenchApplyPOC}"

cmake --preset apple-ios-device-core -S Build/Cmake \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=17.0
cmake --build out/apple-ios-device-core --config Release --parallel

cmake -S examples/ios-benchapply -B out/ios-benchapply-device -G Xcode \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=17.0 \
  -DRefIccMAX_DIR="$PWD/out/apple-ios-device-core" \
  -DICCDEV_BENCHAPPLY_BUNDLE_IDENTIFIER="$bundle_id" \
  -DCMAKE_XCODE_ATTRIBUTE_DEVELOPMENT_TEAM="$TEAM_ID"

xcodebuild -project out/ios-benchapply-device/IccBenchApplyPOC.xcodeproj \
  -target IccBenchApplyPOC -configuration Release -sdk iphoneos \
  -allowProvisioningUpdates -allowProvisioningDeviceRegistration build

xcrun devicectl device install app --device "$DEVICE_ID" \
  "out/ios-benchapply-device/Release-iphoneos/IccBenchApplyPOC.app"
xcrun devicectl device process launch --device "$DEVICE_ID" \
  --console --terminate-existing --timeout 90 \
  "$bundle_id" --exit-after-tests
```

The app uses the ICC logo SVG requested from `https://static.color.org/img/icc-logo.f367b829dca5.svg`.
The visible header bundles a rendered PNG copy for deterministic UIKit loading,
and the iOS home screen uses a generated in-repository app icon asset.

The on-screen UI includes the ICC logo, `color.org` and iccDEV repository
links, selectors for quick, standard, and large workloads, a `Run Benchmark`
button, and a native
`Share Results` button.

The on-screen summary includes a banner with the program name, run date/time,
app version/build, IccProfLib version string (including the git-derived suffix
when built from a Git checkout), and iOS version. The `Share Results` button
opens the native iOS share sheet
for Messages, Mail, AirDrop, and installed share extensions.

The on-screen summary and `Documents/bench-results.json` (readable via
`xcrun devicectl device copy from`) report the median/min/max Mpx/s and
checksum. After timing, the app compares every batch sample with single-pixel
output and checks that ordinary RGB inputs produced finite values. Changing
the workload clears the displayed result until the next run. Use launch
arguments `-workload quick` or `-workload large` to start with another size.
Compare checksums only for matching input seeds, sizes and compiler settings.
`--exit-after-tests` makes the process exit 0/1 for automation. A normal
launch leaves the report visible on screen.

The same sequence is wrapped by:

```bash
TEAM_ID="$TEAM_ID" DEVICE_ID="$DEVICE_ID" \
  examples/ios-benchapply/build-ios.sh device --run-tests
```

For Debug sanitizer QA, set `SANITIZERS=ON`. The helper builds separate
`*-sanitizers` core and app trees with ASan, UBSan, IntegerSanitizer, and
float sanitizer flags, bundles the required Apple sanitizer runtime, and
requires the `ICCDEV_BENCHAPPLY_TESTS PASS` launch sentinel so a dynamic
loader failure cannot be misread as a passing device run. The `--run-tests`
launch waits up to `ICCDEV_LAUNCH_TIMEOUT_SECONDS` seconds (default `120`) and
treats that sentinel as completion if the console attachment stays open after
the tests pass.

```bash
BUILD_CONFIG=Debug SANITIZERS=ON TEAM_ID="$TEAM_ID" DEVICE_ID="$DEVICE_ID" \
  examples/ios-benchapply/build-ios.sh device --run-tests
```

## Build and run on the simulator (no signing needed)

```bash
cmake --preset apple-ios-simulator-core -S Build/Cmake \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=17.0
cmake --build out/apple-ios-simulator-core --config Release --parallel

cmake -S examples/ios-benchapply -B out/ios-benchapply-sim -G Xcode \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=17.0 \
  -DRefIccMAX_DIR="$PWD/out/apple-ios-simulator-core"

xcodebuild -project out/ios-benchapply-sim/IccBenchApplyPOC.xcodeproj \
  -target IccBenchApplyPOC -configuration Release -sdk iphonesimulator \
  CODE_SIGNING_ALLOWED=NO build
```

Install and launch the built `.app` in a booted simulator to review the same
report without a physical device:

```bash
xcrun simctl install booted out/ios-benchapply-sim/Release-iphonesimulator/IccBenchApplyPOC.app
xcrun simctl launch --console-pty --terminate-running-process booted \
  org.color.iccdev.BenchApplyPOC --exit-after-tests
```

The same sequence is wrapped by:

```bash
examples/ios-benchapply/build-ios.sh simulator --run-tests
```

## Scope and gaps

- The app omits the desktop `-suite`, `-perxform`, `-leaf` and `-csv` modes.
- No CTest registration and no CI gate; this is reviewed manually on device.
- Universal `TARGETED_DEVICE_FAMILY "1,2"`: one build targets both iPhone and
  iPad. tvOS/watchOS are out of scope for this POC.
