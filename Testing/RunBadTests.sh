#!/usr/bin/env bash
#################################################################################
# Testing/RunBadTests.sh | iccDEV Project
# Copyright (C) 2026 The International Color Consortium.
#                                        All rights reserved.
#
# Intent: Exercise expected rejection paths with direct CLI invocations.
#################################################################################
# Run after CreateAllProfiles.sh generates the input profiles.
# Each command is a direct invocation. Keep its output and exact exit status.
set -e
script_dir="$(CDPATH= cd "$(dirname "$0")" && pwd)"
if [ -f "$script_dir/path.sh" ]; then
  . "$script_dir/path.sh"
fi
cd "$script_dir"
set +e
set -u

# A missing input can return the same status as a rejected input.
for input in \
  BadTests/collapsed-range.cube \
  BadTests/overflow-sample.cube \
  Calc/argbCalc.icc \
  CalcTest/calcCheckInit.icc \
  CLUT/nonlinear15.icc \
  Named/NamedColorV4.icc \
  PCC/Lab_float-D93_2deg-MAT.icc \
  V2/v2CmykLut16.icc \
  sRGB_v4_ICC_preference.icc \
  BadTests/cve-2023-46602_gamt.tif \
  BadTests/dbz-CIccCamConverter-Hyperbolic-IccCAM_cpp-Line98.icc \
  BadTests/dbz-IccCmm_cpp-Line1466-1468.icc \
  BadTests/hbo-CIccTagJsonChromaticity-ParseJson-IccMpeBasic_cpp-Line4572.json \
  BadTests/hbo-CIccXformNDLut-Apply-IccCmm_cpp-Line6635.icc \
  BadTests/hbo-CTiffImg-ReadLine-TiffImg_cpp-Line370.tiff \
  BadTests/heap-buffer-overflow-icCurvesFromXml-IccTagXml_cpp-Line3294.xml \
  BadTests/huaf-CIccNamedColorCmm-AddXform-IccCmm_cpp-Line10564.icc \
  BadTests/ios-gen-p3-1x1.tif \
  BadTests/leak-CIccSparseMatrix-Init-IccSparseMatrix_cpp-Line182.icc \
  BadTests/leak-CIccTagDict-Read-IccTagDict_cpp-Line787.icc \
  BadTests/leak-CIccTagJsonFactory-CreateTag-IccTagJsonFactory_cpp-Line111.icc \
  BadTests/missing-required.icc \
  BadTests/namedcolor2-count21.icc \
  BadTests/npd-CIccTagSpectralDataInfo-Validate-IccTagBasic_cpp-Line11483.icc \
  BadTests/oob-icFloatNumber-IccCmm_cpp-Line6917.icc \
  BadTests/segv-CIccTagArray-Cleanup-IccTagComposite_cpp-Line1511.icc \
  BadTests/snp-CIccTagJsonSparseMatrixArray-ParseJson.json \
  BadTests/test-data-rgb-8bit.txt \
  BadTests/test-data-rgb-float.txt \
  BadTests/tiff-read-Rec2020rgbSpectral.icc \
  BadTests/ub-CIccOpDefEnvVar-Exec-IccMpeCalc_cpp-Line335.icc \
  BadTests/ub-enum-icSparseMatrixType-IccTagBasic_cpp-L4690.tiff \
  BadTests/ub-invalid-enum-IccMpeCalc_cpp-Line3257.xml \
  BadTests/ub-outside-range-from_json_hpp-Line356.json \
  BadTests/ub-runtime-error-type-confusion-IccTagBasic_cpp-Line12084.xml \
  BadTests/ub-stored-ptr-icFloatNumber-IccTagJson_cpp-Line1700.json \
  BadTests/uio-CIccTagZipUtf8Text-Read-IccTagBasic_cpp-Line1382.icc \
  BadTests/uio-CIccXform-Create-IccCmm_cpp-Line574.icc \
  BadTests/uio-icUInt32Number-IccMpeCalc_cpp-Line4236.icc \
  BadTests/uio-pos-startPos-IccMpeBasic_cpp-Line2799.icc \
  BadTests/utf8-six-byte-invalid.icc \
  BadTests/v4-legacy-display.icc \
  BadTests/zero-tags.icc \
  Display/sRGB_D65_MAT.icc \
  Spectral/ifd/gray-then-palette.tif \
  ApplyDataFiles/XYZValue.txt \
  hybrid/Data/cmykGrays.txt \
  BadTests/{short-rgb,search-short-rgb,sample-index,sample-debug}.json \
  JsonCli/case-{005,023,024,025,033,056,060,064,065,066,077,079,086}.json
do
  if [ ! -f "$input" ] || [ ! -r "$input" ] || [ ! -s "$input" ]; then
    printf 'Missing, unreadable, or empty input: %s\n' "$input" >&2
    exit 1
  fi
done

iccPawgReport BadTests/uio-CIccXform-Create-IccCmm_cpp-Line574.icc
status=$?
printf 'iccPawgReport xform exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccPawgReport BadTests/missing-required.icc
status=$?
printf 'iccPawgReport missing-required exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

# The v4 display has a non-D50 white point (C1) and legacy v2 text tags (#3219).
iccPawgReport BadTests/v4-legacy-display.icc
status=$?
printf 'iccPawgReport v4-legacy-display exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccApplyNamedCmm BadTests/test-data-rgb-8bit.txt 0 0 BadTests/huaf-CIccNamedColorCmm-AddXform-IccCmm_cpp-Line10564.icc 50
status=$?
printf 'iccApplyNamedCmm named-transform exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccFromJson BadTests/snp-CIccTagJsonSparseMatrixArray-ParseJson.json BadTests/out.icc
status=$?
printf 'iccFromJson sparse-matrix exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccDumpProfile -v 100 BadTests/npd-CIccTagSpectralDataInfo-Validate-IccTagBasic_cpp-Line11483.icc ALL
status=$?
printf 'iccDumpProfile spectral-info exit status: %s (expected 255)\n' "$status"
if [ "$status" -ne 255 ]; then exit 1; fi

iccPawgReport BadTests/uio-CIccTagZipUtf8Text-Read-IccTagBasic_cpp-Line1382.icc
status=$?
printf 'iccPawgReport zip-text exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccFromJson BadTests/hbo-CIccTagJsonChromaticity-ParseJson-IccMpeBasic_cpp-Line4572.json BadTests/out.icc
status=$?
printf 'iccFromJson chromaticity exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccFromXml BadTests/ub-runtime-error-type-confusion-IccTagBasic_cpp-Line12084.xml BadTests/out.icc
status=$?
printf 'iccFromXml type-confusion exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccRoundTrip BadTests/dbz-CIccCamConverter-Hyperbolic-IccCAM_cpp-Line98.icc
status=$?
printf 'iccRoundTrip hyperbolic exit status: %s (expected 255)\n' "$status"
if [ "$status" -ne 255 ]; then exit 1; fi

iccApplyProfiles -threads 0 BadTests/cve-2023-46602_gamt.tif BadTests/out.tif 1 0 0 0 0 BadTests/hbo-CIccXformNDLut-Apply-IccCmm_cpp-Line6635.icc 1
status=$?
printf 'iccApplyProfiles ND-LUT exit status: %s (expected 255)\n' "$status"
if [ "$status" -ne 255 ]; then exit 1; fi

iccFromXml BadTests/ub-invalid-enum-IccMpeCalc_cpp-Line3257.xml BadTests/out.icc
status=$?
printf 'iccFromXml invalid-enum exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccApplyNamedCmm BadTests/test-data-rgb-float.txt 0 0 BadTests/oob-icFloatNumber-IccCmm_cpp-Line6917.icc 0
status=$?
printf 'iccApplyNamedCmm missing-tag exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccDumpProfile -v 100 BadTests/uio-icUInt32Number-IccMpeCalc_cpp-Line4236.icc ALL
status=$?
printf 'iccDumpProfile calculator exit status: %s (expected 255)\n' "$status"
if [ "$status" -ne 255 ]; then exit 1; fi

iccTiffDump BadTests/ub-enum-icSparseMatrixType-IccTagBasic_cpp-L4690.tiff
status=$?
printf 'iccTiffDump malformed-TIFF exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccPawgReport BadTests/leak-CIccTagDict-Read-IccTagDict_cpp-Line787.icc
status=$?
printf 'iccPawgReport dictionary exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccPawgReport BadTests/dbz-IccCmm_cpp-Line1466-1468.icc
status=$?
printf 'iccPawgReport CMM exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccFromXml BadTests/heap-buffer-overflow-icCurvesFromXml-IccTagXml_cpp-Line3294.xml BadTests/out.icc
status=$?
printf 'iccFromXml curves exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccRoundTrip BadTests/uio-pos-startPos-IccMpeBasic_cpp-Line2799.icc
status=$?
printf 'iccRoundTrip position exit status: %s (expected 255)\n' "$status"
if [ "$status" -ne 255 ]; then exit 1; fi

iccApplyProfiles BadTests/hbo-CTiffImg-ReadLine-TiffImg_cpp-Line370.tiff BadTests/out.tif 0 0 0 0 1 BadTests/tiff-read-Rec2020rgbSpectral.icc 1
status=$?
printf 'iccApplyProfiles TIFF-read exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccPawgReport BadTests/zero-tags.icc
status=$?
printf 'iccPawgReport zero-tags exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccApplyProfiles BadTests/ios-gen-p3-1x1.tif BadTests/out.tif 0 0 0 0 0 BadTests/ub-CIccOpDefEnvVar-Exec-IccMpeCalc_cpp-Line335.icc 0
status=$?
printf 'iccApplyProfiles environment-op exit status: %s (expected 255)\n' "$status"
if [ "$status" -ne 255 ]; then exit 1; fi

iccRoundTrip BadTests/segv-CIccTagArray-Cleanup-IccTagComposite_cpp-Line1511.icc
status=$?
printf 'iccRoundTrip tag-array exit status: %s (expected 255)\n' "$status"
if [ "$status" -ne 255 ]; then exit 1; fi

iccFromJson BadTests/ub-outside-range-from_json_hpp-Line356.json BadTests/out.icc
status=$?
printf 'iccFromJson matrix exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccFromJson BadTests/ub-stored-ptr-icFloatNumber-IccTagJson_cpp-Line1700.json BadTests/out.icc
status=$?
printf 'iccFromJson stored-pointer exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccToJson BadTests/leak-CIccTagJsonFactory-CreateTag-IccTagJsonFactory_cpp-Line111.icc BadTests/out.json
status=$?
printf 'iccToJson tag-factory exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccToXml BadTests/leak-CIccSparseMatrix-Init-IccSparseMatrix_cpp-Line182.icc BadTests/out.xml
status=$?
printf 'iccToXml sparse-matrix exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

# This tag declares 21 named colours but encodes only 20 entries.
iccToXml BadTests/namedcolor2-count21.icc BadTests/out.xml
status=$?
printf 'iccToXml named-color count exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

# Check the rejection reason as well as the critical-error status (#3281).
report=$(iccDumpProfile -v 1 BadTests/namedcolor2-count21.icc)
status=$?
printf '%s\n' "$report"
printf 'iccDumpProfile named-color capacity exit status: %s (expected 255)\n' "$status"
if [ "$status" -ne 255 ]; then exit 1; fi
if [[ "$report" != *"ncl2 declares 21 colours and 4 device coordinates per colour."* ||
      "$report" != *"The 1004-byte tag fits at most 20 entries of 46 bytes."* ]]; then
  echo "Missing named-color capacity diagnostic" >&2
  exit 1
fi

# The unrelated copyright tag must keep the generic structural error.
report=$(iccDumpProfile -v 1 BadTests/oob-icFloatNumber-IccCmm_cpp-Line6917.icc)
status=$?
printf '%s\n' "$report"
printf 'iccDumpProfile named-color coordinates exit status: %s (expected 255)\n' "$status"
if [ "$status" -ne 255 ]; then exit 1; fi
if [[ "$report" != *"copyrightTag - Tag has invalid structure!"$'\n'* ||
      "$report" != *"ncl2 declares 0 colours and 65536 device coordinates per colour."* ||
      "$report" != *"The reader supports at most 256 device coordinates per colour. The profile data colour space has 3 channels."* ]]; then
  echo "Unexpected copyright or named-color coordinate diagnostic" >&2
  exit 1
fi

# The profile ID is valid; PAWG C1 rejects its six-byte UTF-8 sequence.
iccPawgReport BadTests/utf8-six-byte-invalid.icc
status=$?
printf 'iccPawgReport UTF-8 sequence exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

# Reject the palette on the second page without publishing the grayscale first page.
testing_dir=$PWD
split_dir=$(mktemp -d "$testing_dir/Spectral/split.XXXXXXXX") || exit 1
trap 'cd "$testing_dir" && rm -rf -- "${split_dir:?}"' EXIT
cd "$split_dir" || exit 1
iccSpecSepToTiff --split --all-ifds ../ifd/gray-then-palette.tif gray-palette
status=$?
printf 'iccSpecSepToTiff second-page palette exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi
if [ -e gray-palette ] || [ -L gray-palette ]; then
  printf 'Expected no output at %s/gray-palette\n' "$split_dir" >&2
  exit 1
fi
cd "$testing_dir" || exit 1

# Table output requires legacy stdout. Both configurations work without --table.
iccApplyNamedCmm --table --cfg JsonCli/case-025.json
status=$?
printf 'iccApplyNamedCmm table with output file exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccApplySearch --table --cfg JsonCli/case-066.json
status=$?
printf 'iccApplySearch table with JSON output exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccApplyNamedCmm --cfg BadTests/short-rgb.json
status=$?
printf 'iccApplyNamedCmm incomplete RGB sample exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccApplySearch --cfg BadTests/search-short-rgb.json
status=$?
printf 'iccApplySearch incomplete external RGB sample exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccApplyNamedCmm --cfg BadTests/sample-index.json
status=$?
printf 'iccApplyNamedCmm noninteger sample index exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccApplyNamedCmm --cfg BadTests/sample-debug.json
status=$?
printf 'iccApplyNamedCmm non-array sample debug data exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

# Reject incompatible inputs even if the channel counts agree.
iccApplySearch hybrid/Data/cmykGrays.txt 3 1 Display/sRGB_D65_MAT.icc 1 Display/sRGB_D65_MAT.icc 1 -INIT 1
status=$?
printf 'iccApplySearch CMYK input for RGB exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccApplySearch ApplyDataFiles/XYZValue.txt 3 1 Display/sRGB_D65_MAT.icc 1 Display/sRGB_D65_MAT.icc 1 -INIT 1
status=$?
printf 'iccApplySearch XYZ input for RGB exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

# Expected failures from the JSON CLI exercise.
iccApplyNamedCmm -cfg JsonCli/case-005.json
status=$?
printf 'iccApplyNamedCmm 005 8-bit output exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccApplyNamedCmm -cfg JsonCli/case-023.json
status=$?
printf 'iccApplyNamedCmm 023 legacy input exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccApplyNamedCmm -cfg JsonCli/case-024.json
status=$?
printf 'iccApplyNamedCmm 024 IT8 input exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccApplyNamedCmm -cfg JsonCli/case-033.json
status=$?
printf 'iccApplyNamedCmm 033 intent 41 exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccApplyNamedCmm -cfg JsonCli/case-056.json
status=$?
printf 'iccApplyNamedCmm 056 empty profile sequence exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccApplyNamedCmm -cfg JsonCli/case-060.json
status=$?
printf 'iccApplyNamedCmm 060 value input exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccApplySearch -cfg JsonCli/case-064.json
status=$?
printf 'iccApplySearch 064 three profiles exit status: %s (expected 255)\n' "$status"
if [ "$status" -ne 255 ]; then exit 1; fi

iccApplySearch -cfg JsonCli/case-065.json
status=$?
printf 'iccApplySearch 065 intent 41 exit status: %s (expected 255)\n' "$status"
if [ "$status" -ne 255 ]; then exit 1; fi

iccApplyNamedCmm -cfg JsonCli/case-077.json
status=$?
printf 'iccApplyNamedCmm 077 negative intent exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccApplyNamedCmm -cfg JsonCli/case-079.json
status=$?
printf 'iccApplyNamedCmm 079 unknown encoding exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccApplySearch -cfg JsonCli/case-086.json
status=$?
printf 'iccApplySearch 086 mixed intents exit status: %s (expected 255)\n' "$status"
if [ "$status" -ne 255 ]; then exit 1; fi

# #3226: a thread count above the CMM limit cannot produce a measurement.
iccBenchApply -csv -pixels 32 -repeats 1 -threads 257 0 sRGB_v4_ICC_preference.icc 0
status=$?
printf 'iccBenchApply unsupported thread count exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccFromCube BadTests/collapsed-range.cube BadTests/out.icc
status=$?
printf 'iccFromCube collapsed range exit status: %s (expected 254)\n' "$status"
if [ "$status" -ne 254 ]; then exit 1; fi

iccFromCube BadTests/overflow-sample.cube BadTests/out.icc
status=$?
printf 'iccFromCube overflow sample exit status: %s (expected 252)\n' "$status"
if [ "$status" -ne 252 ]; then exit 1; fi

# A rejected invocation must leave no output, even after a partial grid.
for path in Cube/rejected-{args,range}.cube; do
  if [ -e "$path" ] || [ -L "$path" ]; then
    printf 'Unexpected pre-existing output: %s\n' "$path" >&2
    exit 1
  fi
done

iccApplyToLink Cube/rejected-args.cube 1 2 6 QA 0 1 1 1
status=$?
printf 'iccApplyToLink no profile exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ] || [ -e Cube/rejected-args.cube ]; then exit 1; fi

iccApplyToLink Cube/rejected-args.cube 1 2 6 QA 0 1 1 1 -PCC Missing.icc sRGB_v4_ICC_preference.icc 1
status=$?
printf 'iccApplyToLink leading PCC exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ] || [ -e Cube/rejected-args.cube ]; then exit 1; fi

iccApplyToLink Cube/rejected-args.cube 1 2 6 QA 0 1 1 1 sRGB_v4_ICC_preference.icc 1 -PCC sRGB_v4_ICC_preference.icc -PCC Missing.icc
status=$?
printf 'iccApplyToLink repeated PCC exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ] || [ -e Cube/rejected-args.cube ]; then exit 1; fi

iccApplyToLink Cube/rejected-args.cube 1 2 6 QA 0 1 1 1 -ENV:abc 0 sRGB_v4_ICC_preference.icc 1
status=$?
printf 'iccApplyToLink short ENV exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ] || [ -e Cube/rejected-args.cube ]; then exit 1; fi

iccApplyToLink Cube/rejected-args.cube 1 2 6 QA 0 1 1 1 -ENV:abcde 0 sRGB_v4_ICC_preference.icc 1
status=$?
printf 'iccApplyToLink long ENV exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ] || [ -e Cube/rejected-args.cube ]; then exit 1; fi

# A finite result can still exceed the Cube numeric limit.
iccApplyToLink Cube/rejected-range.cube 1 2 6 QA 0 2e17 1 1 Calc/argbCalc.icc 1
status=$?
printf 'iccApplyToLink out-of-range cube exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ] || [ -e Cube/rejected-range.cube ]; then exit 1; fi

iccApplyToLink BadTests/out.cube 1 2 6 trailing 0 1 0 1 sRGB_v4_ICC_preference.icc 1 -ENV:ambL 30
status=$?
printf 'iccApplyToLink trailing ENV exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccApplyToLink BadTests/out.cube 1 2 6 missing 0 1 0 1 sRGB_v4_ICC_preference.icc 1 -PCC
status=$?
printf 'iccApplyToLink missing PCC path exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

# Distinguish a reversed DeviceLink from a forward link after a CMYK output (#3220).
iccApplyToLink BadTests/out.cube 1 2 6 reverse 0 1 0 1 CLUT/nonlinear15.icc 0
status=$?
printf 'iccApplyToLink reverse DeviceLink exit status: %s (expected 255)\n' "$status"
if [ "$status" -ne 255 ]; then exit 1; fi

iccApplyToLink BadTests/out.cube 1 2 6 named 0 1 1 1 Named/NamedColorV4.icc 0
status=$?
printf 'iccApplyToLink NamedColor exit status: %s (expected 255)\n' "$status"
if [ "$status" -ne 255 ]; then exit 1; fi

iccApplyToLink BadTests/out.cube 1 2 6 mismatch 0 1 0 1 V2/v2CmykLut16.icc 0 CLUT/nonlinear15.icc 0
status=$?
printf 'iccApplyToLink incompatible spaces exit status: %s (expected 255)\n' "$status"
if [ "$status" -ne 255 ]; then exit 1; fi

# A three-channel iccMAX nc0003 endpoint is not an ICC.1 3CLR signature.
iccApplyToLink BadTests/nchannel.icc 0 2 0 nc 0 1 1 1 PCC/Lab_float-D93_2deg-MAT.icc 0
status=$?
printf 'iccApplyToLink V4 nc input exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccApplyToLink BadTests/nchannel.icc 0 2 0 nc 0 1 0 1 PCC/Lab_float-D93_2deg-MAT.icc 0
status=$?
printf 'iccApplyToLink V4 nc output exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

# This calculator intentionally leaves its inverse gamma input unbounded.
iccApplyToLink BadTests/out.cube 1 2 6 nonfinite 0 1 0 1 CalcTest/calcCheckInit.icc 2
status=$?
printf 'iccApplyToLink non-finite sample exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

printf '[OK] Negative CLI coverage commands returned their measured statuses.\n'
