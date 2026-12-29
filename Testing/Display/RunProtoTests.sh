#!/bin/bash
set -e
##
## Copyright (c) 2025 International Color Consortium. All rights reserved.

# Auto-source path.sh if present (sets PATH and LD_LIBRARY_PATH/DYLD_LIBRARY_PATH)
display_dir="$(CDPATH= cd "$(dirname "$0")" && pwd)"
if [ -f "$display_dir/../path.sh" ]; then
	. "$display_dir/../path.sh"
fi
cd "$display_dir"

iccApplyNamedCmm RgbTest.txt 3 0 Rec2020rgbColorimetric.icc 1 ../PCC/XYZ_int-D50_2deg.icc 1
iccApplyNamedCmm RgbTest.txt 3 0 Rec2020rgbSpectral.icc 1 ../PCC/XYZ_int-D50_2deg.icc 1
iccApplyNamedCmm RgbTest.txt 3 0 Rec2020rgbSpectral.icc 1 -pcc ../PCC/Spec400_10_700-D65_20yo2deg-MAT.icc ../PCC/XYZ_int-D50_2deg.icc 1
iccApplyNamedCmm RgbTest.txt 3 0 Rec2020rgbSpectral.icc 1 -pcc ../PCC/Spec400_10_700-D65_40yo2deg-MAT.icc ../PCC/XYZ_int-D50_2deg.icc 1
iccApplyNamedCmm RgbTest.txt 3 0 Rec2020rgbSpectral.icc 1 -pcc ../PCC/Spec400_10_700-D65_60yo2deg-MAT.icc ../PCC/XYZ_int-D50_2deg.icc 1
iccApplyNamedCmm RgbTest.txt 3 0 Rec2020rgbSpectral.icc 1 -pcc ../PCC/Spec400_10_700-D65_80yo2deg-MAT.icc ../PCC/XYZ_int-D50_2deg.icc 1
