# ios-apply-preview

Proof-of-concept iOS/iPadOS app inspired by `iccApplyProfiles`. It generates
an RGB image in memory, applies bundled ICC profiles through `CIccCmm`, and
displays source, applied, and amplified color-delta panels on device.
Manual-review artifact: no CTest registration and no CI gate.

## What it does

Builds a fixed two-link chain:

```
sRGB_v4_ICC_preference.icc -> sRGB_D65_MAT.icc
```

The preview starts at 256 pixels with linear interpolation and relative
colorimetric intent. Changing a selector refreshes all three sRGB panels.
After the two-link chain the app converts the matrix profile values to
Apple sRGB with fixed relative intent, keeping the intermediate RGB in
floating point. The delta panel amplifies absolute RGB8 differences 12x.

Both profiles receive the same intent. With this pair, perceptual and
saturation use `A2B0 -> B2A1` because the source lacks a saturation table and
the destination offers only a colorimetric table. Relative and absolute use
`A2B1 -> B2A1`. Absolute also accounts for media white points.

The report and `Documents/apply-preview-report.json` include the requested
intent, loaded tables and FNV-1a checksum of the applied RGB bytes. Mean and
maximum channel differences are given in RGB8 steps. The JSON also includes
the same differences normalized to the range 0 to 1.

For manual inspection, use `--export-preview --intent relative` as launch
arguments in Xcode. The app decodes the PNG and checks every pixel before
writing `Documents/apply-preview.png`. The intent choices are `perceptual`,
`relative`, `saturation` and `absolute`. Each new run replaces the previous
report and removes any previous preview export.

The iPhone visual shell mirrors the current ICC website export: ICC logo
header, the "Making color seamless between devices and documents" tagline,
brand-blue primary action, mobile-first stacked layout, and a generated ICC app
icon compiled through the Xcode asset catalog. The iPad layout uses a compact
full-screen dashboard with the ICC and repository links preserved so the
preview images and report use the available viewport.

This example uses IccProfLib and UIKit. The desktop `iccApplyProfiles`
tool handles TIFF input and output and JSON configuration.

## Quick start from a fresh clone

From the directory where you want the checkout, clone the repository and run
the helper from its root. It builds the matching `apple-ios-*-core` static
library, configures the Xcode app, and builds the app bundle. Xcode, CMake,
and a booted iOS simulator are required for the simulator smoke run.

```bash
git clone https://github.com/InternationalColorConsortium/iccDEV.git
cd iccDEV
examples/ios-apply-preview/build-ios.sh simulator --open
```

Use a booted simulator for a terminal smoke run:

```bash
examples/ios-apply-preview/build-ios.sh simulator --run-tests
```

Use an unlocked, paired iPhone or iPad for a physical-device build. Set
`TEAM_ID` and `DEVICE_ID` from Xcode and `xcrun devicectl list devices`.
Set `BUNDLE_ID` if your Apple development team requires a custom app bundle
identifier. The helper rejects placeholder signing values before building so a
mistyped local session does not waste a full device build. Unsigned simulator
runs ignore a globally exported placeholder `BUNDLE_ID` and use the default
bundle ID instead.

```bash
TEAM_ID="$TEAM_ID" examples/ios-apply-preview/build-ios.sh device --open
TEAM_ID="$TEAM_ID" DEVICE_ID="$DEVICE_ID" \
  examples/ios-apply-preview/build-ios.sh device --launch
```

## Build and run on an iPhone or iPad

Use an unlocked, paired device with Developer Mode enabled and an Apple
Development signing identity in Xcode. Set your team ID and device identifier
from `xcrun devicectl list devices`. Do not commit signing credentials,
provisioning profiles, device identifiers, generated Xcode projects, or build
outputs. Override the default `org.color.iccdev.ApplyPreviewPOC` bundle ID with
`BUNDLE_ID` when using the helper script, or
`-DICCDEV_APPLYPREVIEW_BUNDLE_IDENTIFIER=...` when configuring CMake directly.
Do not export placeholder values; use values that Xcode can sign for the
selected device.

```bash
bundle_id="${BUNDLE_ID:-org.color.iccdev.ApplyPreviewPOC}"

cmake --preset apple-ios-device-core -S Build/Cmake \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=17.0
cmake --build out/apple-ios-device-core --config Release --parallel

cmake -S examples/ios-apply-preview -B out/ios-apply-preview-device -G Xcode \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=17.0 \
  -DRefIccMAX_DIR="$PWD/out/apple-ios-device-core" \
  -DICCDEV_APPLYPREVIEW_BUNDLE_IDENTIFIER="$bundle_id" \
  -DCMAKE_XCODE_ATTRIBUTE_DEVELOPMENT_TEAM="$TEAM_ID"

xcodebuild -project out/ios-apply-preview-device/IccApplyPreviewPOC.xcodeproj \
  -target IccApplyPreviewPOC -configuration Release -sdk iphoneos \
  -allowProvisioningUpdates -allowProvisioningDeviceRegistration build

xcrun devicectl device install app --device "$DEVICE_ID" \
  "out/ios-apply-preview-device/Release-iphoneos/IccApplyPreviewPOC.app"
xcrun devicectl device process launch --device "$DEVICE_ID" \
  --console --terminate-existing --timeout 90 \
  "$bundle_id" --exit-after-tests
```

Launch without `--exit-after-tests` for hands-on visual review on iPhone or
iPad. Select size, interpolation and rendering intent. Tap `Save to Photos`
below the preview to add the applied panel as an sRGB PNG at the selected
size. This requests add-only access on demand. `Share Report` shares the text.

The same sequence is wrapped by:

```bash
TEAM_ID="$TEAM_ID" DEVICE_ID="$DEVICE_ID" \
  examples/ios-apply-preview/build-ios.sh device --run-tests
```

For Debug sanitizer QA, set `SANITIZERS=ON`. The helper builds separate
`*-sanitizers` core and app trees with ASan, UBSan, IntegerSanitizer, and
float sanitizer flags, bundles the required Apple sanitizer runtime, and
requires the `ICCDEV_APPLYPREVIEW_TESTS PASS` launch sentinel so a dynamic
loader failure cannot be misread as a passing device run. The `--run-tests`
launch waits up to `ICCDEV_LAUNCH_TIMEOUT_SECONDS` seconds (default `120`) and
treats that sentinel as completion if the console attachment stays open after
the tests pass.

```bash
BUILD_CONFIG=Debug SANITIZERS=ON TEAM_ID="$TEAM_ID" DEVICE_ID="$DEVICE_ID" \
  examples/ios-apply-preview/build-ios.sh device --run-tests
```

## Build and run on the simulator

```bash
cmake --preset apple-ios-simulator-core -S Build/Cmake \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=17.0
cmake --build out/apple-ios-simulator-core --config Release --parallel

cmake -S examples/ios-apply-preview -B out/ios-apply-preview-sim -G Xcode \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=17.0 \
  -DRefIccMAX_DIR="$PWD/out/apple-ios-simulator-core"

xcodebuild -project out/ios-apply-preview-sim/IccApplyPreviewPOC.xcodeproj \
  -target IccApplyPreviewPOC -configuration Release -sdk iphonesimulator \
  CODE_SIGNING_ALLOWED=NO build
```

Install and launch the built `.app` in a simulator with `xcrun simctl` to
review the same visual panels without a physical device.

The same sequence is wrapped by:

```bash
examples/ios-apply-preview/build-ios.sh simulator --run-tests
```

## Scope and gaps

- One generated image and one bundled matrix/curve profile chain.
- No TIFF/libtiff dependency, image-file picker, JSON config, threaded CMM, or
  embedded-profile output.
- Universal `TARGETED_DEVICE_FAMILY "1,2"`: one build targets both iPhone and
  iPad. tvOS/watchOS are out of scope for this POC.
