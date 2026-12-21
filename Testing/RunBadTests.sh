#!/usr/bin/env bash
#################################################################################
# Testing/RunBadTests.sh | iccDEV Project
# Copyright (C) 2026 The International Color Consortium.
#                                        All rights reserved.
#
# Intent: Exercise expected rejection paths with direct CLI invocations.
#################################################################################
# Run from Testing/ after building and installing the CLI tools.
# Each command is a direct invocation. Keep its output and exact exit status.
set -u

iccPawgReport BadTests/uio-CIccXform-Create-IccCmm_cpp-Line574.icc
status=$?
printf 'iccPawgReport xform exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

iccPawgReport BadTests/missing-required.icc
status=$?
printf 'iccPawgReport missing-required exit status: %s (expected 1)\n' "$status"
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

iccApplyProfiles BadTests/hbo-CTiffImg-ReadLine-TiffImg_cpp-Line370.tiff BadTests/out.tif 0 0 0 0 1 BadTests/Rec2020rgbSpectral.icc 1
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

# The profile ID is valid; PAWG C1 rejects its six-byte UTF-8 sequence.
iccPawgReport BadTests/utf8-six-byte-invalid.icc
status=$?
printf 'iccPawgReport UTF-8 sequence exit status: %s (expected 1)\n' "$status"
if [ "$status" -ne 1 ]; then exit 1; fi

printf '[OK] Negative CLI coverage commands returned their measured statuses.\n'
