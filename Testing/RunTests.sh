#!/bin/sh
#################################################################################
# Testing/RunTests.sh | iccDEV Project
# Copyright (C) 2024-2026 The International Color Consortium.
#                                        All rights reserved.
#
#  Last Updated: 2026-04-09
#
# Intent: Exercise the literal CLI shapes below after CreateAllProfiles.sh.
# A zero process status is required; color values are not compared here.
#################################################################################
set -e

echo "====================== Entering Testing/RunTests.sh =========================="
command -v iccApplyNamedCmm
command -v iccApplySearch
command -v iccApplyProfiles
command -v iccApplyToLink
command -v iccFromCube
command -v iccToJson
command -v iccFromJson
command -v iccProfileVisualize

echo "==========================================================================="
echo "Test CalcElement Operations return of zero's indicates that something bad happened"
iccApplyNamedCmm Calc/srgbCalcTest.txt 2 0 Calc/srgbCalcTest.icc 3 sRGB_v4_ICC_preference.icc 3

echo "==========================================================================="
echo "Test Extended CalcElement Operations return of zero's indicates that something bad happened"
iccApplyNamedCmm Calc/srgbCalcTest.txt 2 0 Calc/srgbCalc++Test.icc 3 sRGB_v4_ICC_preference.icc 3

echo "==========================================================================="
echo "Test NamedColor"
iccApplyNamedCmm Named/NamedColorTest.txt 2 0 Named/NamedColor.icc 3 -pcc PCC/Lab_float-D50_2deg.icc sRGB_v4_ICC_preference.icc 1

echo "==========================================================================="
echo "Test NamedColor with D93 2degree"
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-D93_2deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3

echo "==========================================================================="
echo "Test NamedColor with D93 10degree"
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-D93_10deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3

echo "==========================================================================="
echo "Test NamedColor with D65 2degree"
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-D65_2deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3

echo "==========================================================================="
echo "Test NamedColor with D65 10degree"
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-D65_10deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3

echo "==========================================================================="
echo "Test NamedColor with D50 2degree"
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-D50_2deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3

echo "==========================================================================="
echo "Test NamedColor with D50 10degree"
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-D50_10deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3

echo "==========================================================================="
echo "Test NamedColor with Illuminant A 2degree"
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-IllumA_2deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3

echo "==========================================================================="
echo "Test NamedColor with Illuminant A 10degree"
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-IllumA_10deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3

echo "==========================================================================="
echo "Test Grayscale GSDF Display link profile with ambient luminance of 20cd/m^2"
iccApplyNamedCmm Display/GrayTest.txt 3 0 -ENV:ambL 20 Display/GrayGSDF.icc 0

echo "==========================================================================="
echo "Test RGB GSDF Display link profile with ambient luminant of 30cd/m^2"
iccApplyNamedCmm Display/RgbTest.txt 3 0 -ENV:ambL 30 Display/RgbGSDF.icc 0

echo "==========================================================================="
echo "Test Fluorescent Color under D93"
iccApplyNamedCmm Named/FluorescentNamedColorTest.txt 2 0 Named/FluorescentNamedColor.icc 3 -pcc PCC/Spec400_10_700-D93_2deg-Abs.icc SpecRef/SixChanCameraRef.icc 1

echo "==========================================================================="
echo "Test Fluorescent Color under D65"
iccApplyNamedCmm Named/FluorescentNamedColorTest.txt 2 0 Named/FluorescentNamedColor.icc 3 -pcc PCC/Spec400_10_700-D65_2deg-Abs.icc SpecRef/SixChanCameraRef.icc 1

echo "==========================================================================="
echo "Test Fluorescent under D50"
iccApplyNamedCmm Named/FluorescentNamedColorTest.txt 2 0 Named/FluorescentNamedColor.icc 3 -pcc PCC/Spec400_10_700-D50_10deg-Abs.icc SpecRef/SixChanCameraRef.icc 1

echo "==========================================================================="
echo "Test Fluorescent under Illuminant A"
iccApplyNamedCmm Named/FluorescentNamedColorTest.txt 2 0 Named/FluorescentNamedColor.icc 3 -pcc PCC/Spec400_10_700-IllumA_2deg-Abs.icc SpecRef/SixChanCameraRef.icc 1

echo "==========================================================================="
# Same colours and the same chain as the Fluorescent cases above, but the spectral PCS
# is a sparse matrix rather than a dense bi-spectral grid, so this drives
# CIccPcsStepSrcSparseMatrix.  The two profiles encode the same colours, so the output
# should track the Fluorescent output closely, allowing for the sparse profile storing
# its matrices in quantised UInt8/UInt16 encodings.
echo "Test Sparse Matrix Named Color under D50"
iccApplyNamedCmm Named/FluorescentNamedColorTest.txt 2 0 Named/SparseMatrixNamedColor.icc 3 -pcc PCC/Spec400_10_700-D50_2deg-Abs.icc SpecRef/SixChanCameraRef.icc 1

echo "==========================================================================="
# The same profile plus an authored 50% tint matrix, which is the midpoint of each
# colour's tint-zero and full-tint matrices (plus one tiny off-diagonal probe entry so
# the two matrices differ in sparsity).  Its output should match the run above at every
# tint; the 0.5 rows are the interesting ones, authored here and interpolated there.
echo "Test Sparse Matrix Named Color with authored 50% tint step under D50"
iccApplyNamedCmm Named/FluorescentNamedColorTest.txt 2 0 Named/SparseMatrixNamedColorTint.icc 3 -pcc PCC/Spec400_10_700-D50_2deg-Abs.icc SpecRef/SixChanCameraRef.icc 1

echo "==========================================================================="
echo "Test Six Channel Reflectance Camera"
iccApplyNamedCmm SpecRef/sixChanTest.txt 2 0 SpecRef/SixChanCameraRef.icc 3 PCC/Spec400_10_700-D50_2deg-Abs.icc 3

echo "==========================================================================="
echo "Test Six Channel Reflectance Camera to Lab"
iccApplyNamedCmm SpecRef/sixChanTest.txt 3 0 SpecRef/SixChanCameraRef.icc 3 -pcc PCC/Spec400_10_700-D50_2deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3

echo "==========================================================================="
echo "Test Six Channel Reflectance Camera reflectance under D93 to Lab"
iccApplyNamedCmm SpecRef/sixChanTest.txt 3 0 SpecRef/SixChanCameraRef.icc 3 -pcc PCC/Spec400_10_700-D93_2deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3

echo "==========================================================================="
echo "Test 380_5_780 Reflectance under D50 to XYZ"
iccApplyNamedCmm ApplyDataFiles/cc_ref-380_5_780.txt 1 0 PCC/Spec380_5_780-D50_2deg.icc 3 PCC/XYZ_float-D50_2deg.icc 3

echo "==========================================================================="
echo "Test 380_10_730 Reflectance under D50 to XYZ"
iccApplyNamedCmm ApplyDataFiles/cc_ref-380_10_730.txt 1 0 PCC/Spec380_10_730-D50_2deg.icc 3 PCC/XYZ_float-D50_2deg.icc 3

echo "==========================================================================="
echo "CalcElement based aRGB profile test"
iccApplyNamedCmm -debugcalc Calc/srgbCalcTest.txt 3 0 Calc/argbCalc.icc 1

echo "==========================================================================="
echo "Exercise JSON conversion (content parity is not asserted here)"
JSON_RT_DIR="$(mktemp -d "${TMPDIR:-/tmp}/iccdev-json-roundtrip.XXXXXX")"
JSON_RT_FILE="$JSON_RT_DIR/sRGB_v4_ICC_preference.json"
JSON_RT_PROFILE="$JSON_RT_DIR/sRGB_v4_ICC_preference_rt.icc"
iccToJson sRGB_v4_ICC_preference.icc "$JSON_RT_FILE"
iccFromJson "$JSON_RT_FILE" "$JSON_RT_PROFILE"
if [ ! -s "$JSON_RT_PROFILE" ]; then
	echo "JSON conversion wrote no profile" >&2
	exit 1
fi
echo "JSON conversion wrote a nonempty profile"
rm -rf "$JSON_RT_DIR"

echo "==========================================================================="
echo "Test iccProfileVisualize with sRGBv4_preference"
VIZ_DIR="$(mktemp -d "${TMPDIR:-/tmp}/iccdev-profile-visualize.XXXXXX")" || exit 1
cleanup_visualize() {
    rm -rf "$VIZ_DIR"
}
trap cleanup_visualize EXIT
cp sRGB_v4_ICC_preference.icc "$VIZ_DIR/"
(
	cd "$VIZ_DIR"
	iccProfileVisualize sRGB_v4_ICC_preference.icc
)
cleanup_visualize
trap - EXIT

echo "==========================================================================="
echo "Exercise selected JSON and direct CLI cases"
# Inputs are in JsonCli; generated profiles come from CreateAllProfiles.sh.
# 001: encoding=value
iccApplyNamedCmm -cfg JsonCli/case-001.json
# 003: encoding=unitFloat
iccApplyNamedCmm -cfg JsonCli/case-003.json
# 004: encoding=percent
iccApplyNamedCmm -cfg JsonCli/case-004.json
# 005: encoding=8Bit
if iccApplyNamedCmm -cfg JsonCli/case-005.json; then echo "[FAIL] JSON CLI case 005: expected exit 1" >&2; exit 1; else status=$?; [ "$status" -eq 1 ] || { echo "[FAIL] JSON CLI case 005: exit $status, expected 1" >&2; exit 1; }; fi
# 007: encoding=16BitV2
iccApplyNamedCmm -cfg JsonCli/case-007.json
# 023: srcType=legacy
if iccApplyNamedCmm -cfg JsonCli/case-023.json; then echo "[FAIL] JSON CLI case 023: expected exit 1" >&2; exit 1; else status=$?; [ "$status" -eq 1 ] || { echo "[FAIL] JSON CLI case 023: exit $status, expected 1" >&2; exit 1; }; fi
# 024: srcType=it8
if iccApplyNamedCmm -cfg JsonCli/case-024.json; then echo "[FAIL] JSON CLI case 024: expected exit 1" >&2; exit 1; else status=$?; [ "$status" -eq 1 ] || { echo "[FAIL] JSON CLI case 024: exit $status, expected 1" >&2; exit 1; }; fi
# 025: dstFile=/tmp/output
iccApplyNamedCmm -cfg JsonCli/case-025.json
# 032: intent=3
iccApplyNamedCmm -cfg JsonCli/case-032.json
# 033: intent=41
if iccApplyNamedCmm -cfg JsonCli/case-033.json; then echo "[FAIL] JSON CLI case 033: expected exit 1" >&2; exit 1; else status=$?; [ "$status" -eq 1 ] || { echo "[FAIL] JSON CLI case 033: exit $status, expected 1" >&2; exit 1; }; fi
# 049: iccEnvVars
iccApplyNamedCmm -cfg JsonCli/case-049.json
# 050: pccEnvVars
iccApplyNamedCmm -cfg JsonCli/case-050.json
# 052: pccFile=sRGB
iccApplyNamedCmm -cfg JsonCli/case-052.json
# 054: 2-profile chain
iccApplyNamedCmm -cfg JsonCli/case-054.json
# 055: 3-profile chain mixed intents
iccApplyNamedCmm -cfg JsonCli/case-055.json
# 056: empty profileSequence
if iccApplyNamedCmm -cfg JsonCli/case-056.json; then echo "[FAIL] JSON CLI case 056: expected exit 1" >&2; exit 1; else status=$?; [ "$status" -eq 1 ] || { echo "[FAIL] JSON CLI case 056: exit $status, expected 1" >&2; exit 1; }; fi
# 059: colorData.encoding=16Bit
iccApplyNamedCmm -cfg JsonCli/case-059.json
# 060: colorData.encoding=value
if iccApplyNamedCmm -cfg JsonCli/case-060.json; then echo "[FAIL] JSON CLI case 060: expected exit 1" >&2; exit 1; else status=$?; [ "$status" -eq 1 ] || { echo "[FAIL] JSON CLI case 060: exit $status, expected 1" >&2; exit 1; }; fi
# 064: search: 3-profile chain
if iccApplySearch -cfg JsonCli/case-064.json; then echo "[FAIL] JSON CLI case 064: expected exit 255" >&2; exit 1; else status=$?; [ "$status" -eq 255 ] || { echo "[FAIL] JSON CLI case 064: exit $status, expected 255" >&2; exit 1; }; fi
# 065: search: BPC intent=41
if iccApplySearch -cfg JsonCli/case-065.json; then echo "[FAIL] JSON CLI case 065: expected exit 255" >&2; exit 1; else status=$?; [ "$status" -eq 255 ] || { echo "[FAIL] JSON CLI case 065: exit $status, expected 255" >&2; exit 1; }; fi
# 066: search: adjustPcsLuminance=true
iccApplySearch -cfg JsonCli/case-066.json
# 067: search: useV5SubProfile=true
iccApplySearch -cfg JsonCli/case-067.json
# 068: search: initial.interpolation
iccApplySearch -cfg JsonCli/case-068.json
# 069: search: pccWeights with weight=1.0
iccApplySearch -cfg JsonCli/case-069.json
# 070: search: 8Bit encoding
iccApplySearch -cfg JsonCli/case-070.json
# 071: applyProfiles: dstEnc=8Bit
if iccApplyProfiles -cfg JsonCli/case-071.json; then echo "[FAIL] JSON CLI case 071: expected exit 1" >&2; exit 1; else status=$?; [ "$status" -eq 1 ] || { echo "[FAIL] JSON CLI case 071: exit $status, expected 1" >&2; exit 1; }; fi
# 072: applyProfiles: dstEnc=16Bit
if iccApplyProfiles -cfg JsonCli/case-072.json; then echo "[FAIL] JSON CLI case 072: expected exit 1" >&2; exit 1; else status=$?; [ "$status" -eq 1 ] || { echo "[FAIL] JSON CLI case 072: exit $status, expected 1" >&2; exit 1; }; fi
# 077: negative intent=-1
if iccApplyNamedCmm -cfg JsonCli/case-077.json; then echo "[FAIL] JSON CLI case 077: expected exit 1" >&2; exit 1; else status=$?; [ "$status" -eq 1 ] || { echo "[FAIL] JSON CLI case 077: exit $status, expected 1" >&2; exit 1; }; fi
# 079: invalid encoding=BOGUS
if iccApplyNamedCmm -cfg JsonCli/case-079.json; then echo "[FAIL] JSON CLI case 079: expected exit 1" >&2; exit 1; else status=$?; [ "$status" -eq 1 ] || { echo "[FAIL] JSON CLI case 079: exit $status, expected 1" >&2; exit 1; }; fi
# 080: numeric encoding=3
iccApplyNamedCmm -cfg JsonCli/case-080.json
# 081: empty data array
iccApplyNamedCmm -cfg JsonCli/case-081.json
# 083: all fields set
iccApplyNamedCmm -cfg JsonCli/case-083.json
# 084: all booleans true
iccApplyNamedCmm -cfg JsonCli/case-084.json
# 086: search: mixed intents+interp+bpc
if iccApplySearch -cfg JsonCli/case-086.json; then echo "[FAIL] JSON CLI case 086: expected exit 255" >&2; exit 1; else status=$?; [ "$status" -eq 255 ] || { echo "[FAIL] JSON CLI case 086: exit $status, expected 255" >&2; exit 1; }; fi
# 087: srcFile=legacy external
iccApplyNamedCmm -cfg JsonCli/case-087.json
# 088: srcFile=json external
iccApplyNamedCmm -cfg JsonCli/case-088.json
# 091: cli: 16Bit enc(5)
iccApplyNamedCmm JsonCli/cli-16bit.txt 5 1 Display/sRGB_D65_MAT.icc 1
# 097: search cli: -debugcalc
iccApplySearch -debugcalc JsonCli/cli-float.txt 3 1 Display/sRGB_D65_MAT.icc 1 Display/sRGB_D65_MAT.icc 1 -INIT 1
# 105: applyProfiles: 2-profile chain real TIFF
iccApplyProfiles -cfg JsonCli/case-105.json
# 108: profiles cli: basic same-enc
iccApplyProfiles JsonCli/rgb-4x4-8bit.tif /tmp/cli-tiff-basic.tif 0 0 0 0 1 Display/sRGB_D65_MAT.icc 1
# 110: profiles cli: 16-bit enc(2)
iccApplyProfiles JsonCli/rgb-4x4-8bit.tif /tmp/cli-tiff-16bit.tif 2 0 0 0 1 Display/sRGB_D65_MAT.icc 1
# 112: profiles cli: LZW(1)+embed(1)
iccApplyProfiles JsonCli/rgb-4x4-8bit.tif /tmp/cli-tiff-lzw-embed.tif 1 1 0 1 1 Display/sRGB_D65_MAT.icc 1
# 114: profiles cli: 16src->float+embed
iccApplyProfiles JsonCli/rgb-4x4-16bit.tif /tmp/cli-tiff-16to-float.tif 3 0 0 1 1 Display/sRGB_D65_MAT.icc 1
# 119: cli named: float enc(3) prec(10)
iccApplyNamedCmm JsonCli/cli-float.txt 3:10 1 Display/sRGB_D65_MAT.icc 1
# 120: cli named: BPC intent(40)
iccApplyNamedCmm JsonCli/cli-float.txt 3 1 Display/sRGB_D65_MAT.icc 40
# 124: search cli: BPC intent(40)
iccApplySearch JsonCli/cli-float.txt 3 1 Display/sRGB_D65_MAT.icc 40 Display/sRGB_D65_MAT.icc 40 -INIT 0
# 125: search cli: linear interp(0)
iccApplySearch JsonCli/cli-float.txt 3 0 Display/sRGB_D65_MAT.icc 1 Display/sRGB_D65_MAT.icc 1 -INIT 1
echo "[OK] Selected JSON CLI cases"

echo "==========================================================================="
echo "Exercise ICC to cube, DeviceLink, and cube to ICC conversions"
CUBE_DIR="$(mktemp -d "${TMPDIR:-/tmp}/iccdev-cube-coverage.XXXXXX")" || exit 1
trap 'rm -rf "$CUBE_DIR"' EXIT
iccApplyToLink "$CUBE_DIR/sRGB-v4.cube" 1 17 6 ci-code-coverage 0.0 1.0 0 1 sRGB_v4_ICC_preference.icc 2
iccFromCube "$CUBE_DIR/sRGB-v4.cube" "$CUBE_DIR/sRGB-v4.cube.icc"
iccApplyToLink "$CUBE_DIR/sRGB-v4-link.icc" 0 17 0 ci-code-coverage 0.0 1.0 0 1 sRGB_v4_ICC_preference.icc 2
iccApplyToLink "$CUBE_DIR/sRGB-v5-link.icc" 0 17 1 ci-code-coverage 0.0 1.0 0 1 sRGB_v4_ICC_preference.icc 2
iccFromCube Cube/domain.cube "$CUBE_DIR/domain.icc"
iccFromCube Cube/input-range.cube "$CUBE_DIR/input-range.icc"
rm -rf "$CUBE_DIR"
trap - EXIT
echo "[OK] Cube and DeviceLink conversions"

echo "====================== Exiting Testing/RunTests.sh =========================="
