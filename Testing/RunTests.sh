#!/bin/sh
#################################################################################
# Testing/RunTests.sh | iccDEV Project
# Copyright (C) 2024-2026 The International Color Consortium.
#                                        All rights reserved.
#
#  Last Updated: 2026-04-09
#
# Intent: iccDEV CICD
#################################################################################
set -e

# Auto-source path.sh if present (sets PATH and LD_LIBRARY_PATH/DYLD_LIBRARY_PATH)
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
if [ -f "$SCRIPT_DIR/path.sh" ]; then
	# shellcheck source=/dev/null
	. "$SCRIPT_DIR/path.sh"
fi

echo "====================== Entering Testing/RunTests.sh =========================="
RUNTEST_STATUS=0

if ! command -v iccApplyNamedCmm > /dev/null
then
	exit 1
fi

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
echo "Test JSON round-trip (iccToJson / iccFromJson)"
if command -v iccToJson > /dev/null && command -v iccFromJson > /dev/null
then
	JSON_RT_DIR="${TMPDIR:-/tmp}/iccdev-json-roundtrip-$$"
	rm -rf "$JSON_RT_DIR"
	mkdir -p "$JSON_RT_DIR" || exit 1
	JSON_RT_FILE="$JSON_RT_DIR/sRGB_v4_ICC_preference.json"
	JSON_RT_PROFILE="$JSON_RT_DIR/sRGB_v4_ICC_preference_rt.icc"
	iccToJson sRGB_v4_ICC_preference.icc "$JSON_RT_FILE"
	iccFromJson "$JSON_RT_FILE" "$JSON_RT_PROFILE"
	if [ -f "$JSON_RT_PROFILE" ]; then
		echo "JSON round-trip: PASS"
	else
		echo "JSON round-trip: FAIL"
		RUNTEST_STATUS=1
	fi
	if [ -d ColorSpace ]
	then
		if [ ! -d ColorSpace/SDR ] || [ ! -d ColorSpace/SDR/invalid ] || [ ! -d ColorSpace/HDR/invalid ]
		then
			echo "[FAIL] ColorSpace authored fixture directories are incomplete"
			RUNTEST_STATUS=1
		elif ! command -v iccFromXml > /dev/null || ! command -v iccDumpProfile > /dev/null
		then
			echo "[FAIL] ColorSpace authored checks require iccFromXml and iccDumpProfile"
			RUNTEST_STATUS=1
		else
			for document in ColorSpace/SDR/*.json ColorSpace/HDR/*.json
			do
				if [ ! -f "$document" ]
				then
					echo "[FAIL] Missing authored ColorSpace JSON: $document"
					RUNTEST_STATUS=1
					continue
				fi
				rm -f "$JSON_RT_PROFILE"
				if ! converter_output="$(iccFromJson "$document" "$JSON_RT_PROFILE" 2>&1)"
				then
					echo "[FAIL] Authored ColorSpace JSON import: $document"
					printf '%s\n' "$converter_output"
					RUNTEST_STATUS=1
					continue
				fi
				name=${document##*/}
				if [ ! -s "$JSON_RT_PROFILE" ] || ! cmp -s "$JSON_RT_PROFILE" "${document%.json}.icc" ||
				   ! cmp -s "$JSON_RT_PROFILE" "ColorSpace/Images/valid/${name%.json}.icc"
				then
					echo "[FAIL] Authored ColorSpace JSON/ICC byte parity: $document"
					RUNTEST_STATUS=1
					continue
				fi
				dump_rc=0
				dump_report="$(iccDumpProfile -v "$JSON_RT_PROFILE" 2>&1)" || dump_rc=$?
				if [ "$dump_rc" -eq 0 ] && printf '%s\n' "$dump_report" | grep -Fq 'Profile is valid for version'
				then
					echo "[OK] Authored ColorSpace JSON: $document"
				else
					echo "[FAIL] Authored ColorSpace JSON validation: $document"
					printf '%s\n' "$dump_report"
					RUNTEST_STATUS=1
				fi
			done
			for document in ColorSpace/SDR/invalid/*.xml ColorSpace/SDR/invalid/*.json ColorSpace/HDR/invalid/*.xml ColorSpace/HDR/invalid/*.json
			do
				if [ ! -f "$document" ]
				then
					echo "[FAIL] Missing invalid ColorSpace fixture: $document"
					RUNTEST_STATUS=1
					continue
				fi
				case "$document" in
					*.xml) converter=iccFromXml ;;
					*.json) converter=iccFromJson ;;
				esac
				name=${document##*/}
				name=${name%.*}
				expected_verdict='Profile violates ICC specification'
				expected_rc=0
				case "$name" in
					bt2020-missing-btoa0|displayp3-missing-atob0)
						expected_verdict='Profile has Critical Error(s) that violate ICC specification'
						expected_rc=255
						case "$name" in
							bt2020-*) expected_diagnostic="ColorSpace profile missing 'B2A0'" ;;
							*) expected_diagnostic="ColorSpace profile missing 'A2B0'" ;;
						esac
						;;
					lab-pcs) expected_diagnostic='HDR ColorSpace requires XYZ PCS' ;;
					xyz-data-space) expected_diagnostic='HDR ColorSpace requires RGB data' ;;
					transfer-14-no-hagc) expected_diagnostic='HDR ColorSpace TransferCharacteristics=14' ;;
					*) echo "[FAIL] No expected verdict for $document"; RUNTEST_STATUS=1; continue ;;
				esac
				rm -f "$JSON_RT_PROFILE"
				converter_rc=0
				converter_output="$("$converter" "$document" "$JSON_RT_PROFILE" 2>&1)" || converter_rc=$?
				if [ "$converter_rc" -ne 1 ] || ! cmp -s "$JSON_RT_PROFILE" "ColorSpace/Images/invalid/$name.icc"
				then
					echo "[FAIL] Invalid ColorSpace import or byte parity (exit $converter_rc): $document"
					printf '%s\n' "$converter_output"
					RUNTEST_STATUS=1
					continue
				fi
				dump_rc=0
				dump_report="$(iccDumpProfile -v "$JSON_RT_PROFILE" 2>&1)" || dump_rc=$?
				if [ "$dump_rc" -eq "$expected_rc" ] &&
				   printf '%s\n' "$dump_report" | grep -Fq "$expected_verdict" &&
				   printf '%s\n' "$dump_report" | grep -Fq "$expected_diagnostic"
				then
					echo "[OK] Invalid ColorSpace rejected: $document"
				else
					echo "[FAIL] Invalid ColorSpace verdict: $document"
					printf '%s\n' "$dump_report"
					RUNTEST_STATUS=1
				fi
			done
		fi
	fi
	rm -rf "$JSON_RT_DIR"
else
	echo "iccToJson/iccFromJson not found -- skipping JSON tests"
	if [ "${ICCDEV_REQUIRE_JSON_ROUNDTRIP:-0}" = "1" ]; then
		RUNTEST_STATUS=1
	fi
fi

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


echo "====================== Exiting Testing/RunTests.sh =========================="
exit "$RUNTEST_STATUS"
