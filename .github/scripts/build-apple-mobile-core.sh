#!/usr/bin/env bash
# Copyright (c) International Color Consortium.
# SPDX-License-Identifier: BSD-3-Clause
# See LICENSE.md for the complete license text.

set -euo pipefail

# shellcheck disable=SC1091
source "$GITHUB_WORKSPACE/.github/scripts/sanitize-sed.sh"

sdk_manifest="${RUNNER_TEMP}/iccdev-apple-sdks.txt"
xcodebuild -showsdks > "$sdk_manifest"

mkdir artifacts
cp LICENSE.md artifacts/LICENSE.md
cp Build/Cmake/Packaging/THIRD-PARTY-NOTICES.md artifacts/
nlohmann_prefix="$(brew --prefix nlohmann-json)"
json_package_dir="$nlohmann_prefix/share/cmake/nlohmann_json"
nlohmann_license_root="artifacts/third-party-licenses/nlohmann-json"
nlohmann_attribution_root="$nlohmann_license_root/runtime-attributions"
mkdir -p "$nlohmann_attribution_root"
cp -L "$nlohmann_prefix/LICENSE.MIT" "$nlohmann_license_root/LICENSE.MIT"
attribution_count=0
while IFS= read -r header; do
  owners="$(grep '^// SPDX-FileCopyrightText:' "$header" || true)"
  if [ -n "$owners" ] && grep -Fqv 'Niels Lohmann' <<< "$owners"; then
    relative="${header#"$nlohmann_prefix/include/"}"
    destination="$nlohmann_attribution_root/$relative"
    mkdir -p "$(dirname "$destination")"
    cp -L "$header" "$destination"
    attribution_count=$((attribution_count + 1))
  fi
done < <(
  find "$nlohmann_prefix/include/nlohmann" -type f \
    \( -name '*.hpp' -o -name '*.h' \) -print | sort
)
if [ "$attribution_count" -lt 4 ]; then
  echo "::error::nlohmann-json runtime attribution headers are incomplete"
  exit 1
fi
for attribution in \
  nlohmann/detail/conversions/to_chars.hpp \
  nlohmann/detail/meta/cpp_future.hpp \
  nlohmann/detail/output/serializer.hpp \
  nlohmann/thirdparty/hedley/hedley.hpp; do
  test -s "$nlohmann_attribution_root/$attribution"
done
artifact_manifest="artifacts/manifest.txt"
: > "$artifact_manifest"

targets=(
  "apple-ios-device-core|iphoneos"
  "apple-ios-device-extended-core|iphoneos"
  "apple-ios-simulator-core|iphonesimulator"
  "apple-ios-simulator-extended-core|iphonesimulator"
  "apple-tvos-device-core|appletvos"
  "apple-tvos-device-extended-core|appletvos"
  "apple-tvos-simulator-core|appletvsimulator"
  "apple-tvos-simulator-extended-core|appletvsimulator"
  "apple-watchos-device-core|watchos"
  "apple-watchos-device-extended-core|watchos"
  "apple-watchos-simulator-core|watchsimulator"
  "apple-watchos-simulator-extended-core|watchsimulator"
  "apple-visionos-device-core|xros"
  "apple-visionos-device-extended-core|xros"
  "apple-visionos-simulator-core|xrsimulator"
  "apple-visionos-simulator-extended-core|xrsimulator"
)

built_count=0
for target in "${targets[@]}"; do
  IFS='|' read -r preset sdk <<< "$target"
  if ! grep -qF -- "-sdk ${sdk}" "$sdk_manifest"; then
    printf '%s|%s|skipped: SDK unavailable\n' "$preset" "$sdk" >> "$artifact_manifest"
    continue
  fi

  if [[ "$preset" == *-extended-core && -f "$json_package_dir/nlohmann_jsonConfig.cmake" ]]; then
    cmake --preset "$preset" -S Build/Cmake "-Dnlohmann_json_DIR=$json_package_dir"
  else
    cmake --preset "$preset" -S Build/Cmake
  fi
  cmake --build "out/${preset}" --parallel "$(sysctl -n hw.ncpu)"

  output_dir="artifacts/${preset}"
  mkdir -p "$output_dir"

  components=(
    "IccProfLib|IccProfLib2-static|IccProfLibVer.h"
  )
  if [[ "$preset" == *-extended-core ]]; then
    components+=(
      "IccXML|IccXML2-static|IccLibXMLVer.h"
      "IccJSON|IccJSON2-static|IccLibJSONVer.h"
      "IccConnect|IccConnect2-static|IccLibConnectVer.h"
    )
  fi
  for component in "${components[@]}"; do
    IFS='|' read -r library_dir library_name version_header_name <<< "$component"
    library="out/${preset}/${library_dir}/lib${library_name}.a"
    version_header="out/${preset}/${library_dir}/${version_header_name}"
    test -f "$library"
    test -f "$version_header"
    cp "$library" "$version_header" "$output_dir/"
  done
  printf '%s|%s|built\n' "$preset" "$sdk" >> "$artifact_manifest"
  built_count=$((built_count + 1))
done

if [[ "$built_count" -eq 0 ]]; then
  echo "No supported Apple mobile SDKs are installed on this runner." >&2
  exit 1
fi

{
  echo "### Apple mobile core libraries"
  echo ""
  echo "| Preset | SDK | Result |"
  echo "|---|---|---|"
  while IFS='|' read -r preset sdk result; do
    printf '| '
    sanitize_line "$preset"
    printf ' | '
    sanitize_line "$sdk"
    printf ' | '
    sanitize_line "$result"
    echo ' |'
  done < "$artifact_manifest"
} >> "$GITHUB_STEP_SUMMARY"  # elements-sanitized

python3 .github/scripts/validate-apple-mobile-core-artifact.py artifacts
