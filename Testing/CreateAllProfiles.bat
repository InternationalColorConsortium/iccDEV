@echo off
setlocal EnableExtensions DisableDelayedExpansion
if not "%~2"=="" goto usage
if not "%~1"=="" if /i not "%~1"=="clean" goto usage
pushd "%~dp0" || exit /b 1
if exist path.bat call .\path.bat
call :profiles %~1
set "status=%ERRORLEVEL%"
popd
exit /b %status%

:usage
echo Usage: CreateAllProfiles.bat [clean] 1>&2
exit /b 1

:profiles
if /i "%~1"=="clean" goto do_begin
where iccFromXml || exit /b 1
where iccFromJson || exit /b 1
:do_begin

cd Calc || exit /b 1
if /i not "%~1"=="clean" goto do_Calc
del /F/Q *.icc 2>NUL:
if exist generated-argbCalc.json del /F/Q generated-argbCalc.json
goto end_Calc
:do_Calc
@echo on
iccFromXml CameraModel.xml CameraModel.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml ElevenChanKubelkaMunk.xml ElevenChanKubelkaMunk.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml RGBWProjector.xml RGBWProjector.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml argbCalc.xml argbCalc.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml srgbCalcTest.xml srgbCalcTest.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml srgbCalc++Test.xml srgbCalc++Test.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@echo off
REM calcImport.xml is not a standalone XML file
REM calcVars.xml is not a standalone XML file
:end_Calc

cd ..\CalcTest || exit /b 1
if /i not "%~1"=="clean" goto do_CalcTest
REM Keep the committed non-XML fixtures and remove only generated outputs.
del /F/Q calcCheckInit.icc calcExercizeOps.icc 2>NUL:
goto end_CalcTest
:do_CalcTest
@echo on
iccFromXml calcCheckInit.xml   calcCheckInit.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml calcExercizeOps.xml calcExercizeOps.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@echo off
:end_CalcTest

cd ..\CLUT || exit /b 1
if /i not "%~1"=="clean" goto do_CLUT
del /F/Q nonlinear15.icc nonlinear15-json.icc generated-pairwise.icc xclr-input.icc xclr-xyz.icc 2>NUL
goto end_CLUT
:do_CLUT
@echo on
iccFromXml nonlinear15.xml nonlinear15.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml xclr-input.xml xclr-input.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@echo off
:end_CLUT

cd ..\CMYK-3DLUTs || exit /b 1
if /i not "%~1"=="clean" goto do_CMYK-3DLUTs
del /F/Q *.icc 2>NUL:
goto end_CMYK-3DLUTs
:do_CMYK-3DLUTs
@echo on
iccFromXml CMYK-3DLUTs.xml  CMYK-3DLUTs.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml CMYK-3DLUTs2.xml CMYK-3DLUTs2.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@echo off
:end_CMYK-3DLUTs

cd ..\Display || exit /b 1
if /i not "%~1"=="clean" goto do_Display
del /F/Q *.icc 2>NUL:
goto end_Display
:do_Display
@echo on
iccFromXml GrayGSDF.xml GrayGSDF.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml LCDDisplay.xml LCDDisplay.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml LaserProjector.xml LaserProjector.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Rec2020rgbColorimetric.xml Rec2020rgbColorimetric.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Rec2020rgbSpectral.xml Rec2020rgbSpectral.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Rec2100HlgFull.xml Rec2100HlgFull.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Rec2100HlgNarrow.xml Rec2100HlgNarrow.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml RgbGSDF.xml RgbGSDF.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml SpectralObserverElements.xml SpectralObserverElements.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml SpectralRangeTags.xml SpectralRangeTags.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml sRGB_D65_MAT-300cdm2.xml sRGB_D65_MAT-300cdm2.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml sRGB_D65_MAT-500cdm2.xml sRGB_D65_MAT-500cdm2.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml sRGB_D65_MAT.xml       sRGB_D65_MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml sRGB_D65_colorimetric.xml sRGB_D65_colorimetric.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@echo off
:end_Display

cd ..\Encoding || exit /b 1
if /i not "%~1"=="clean" goto do_Encoding
del /F/Q *.icc 2>NUL:
goto end_Encoding
:do_Encoding
@echo on
iccFromXml ISO22028-Encoded-sRGB.xml ISO22028-Encoded-sRGB.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml ISO22028-Encoded-bg-sRGB.xml ISO22028-Encoded-bg-sRGB.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml sRgbEncoding.xml sRgbEncoding.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml sRgbEncodingOverrides.xml sRgbEncodingOverrides.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@echo off
:end_Encoding

cd ..\ICS || exit /b 1
if /i not "%~1"=="clean" goto do_ICS
del /F/Q *.icc 2>NUL:
goto end_ICS
:do_ICS
@echo on
iccFromXml Lab_float-D65_2deg-Part1.xml    Lab_float-D65_2deg-Part1.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Lab_float-IllumA_2deg-Part2.xml Lab_float-IllumA_2deg-Part2.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Lab_int-D65_2deg-Part1.xml      Lab_int-D65_2deg-Part1.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Lab_int-IllumA_2deg-Part2.xml   Lab_int-IllumA_2deg-Part2.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Rec2100HlgFull-Part1.xml Rec2100HlgFull-Part1.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Rec2100HlgFull-Part2.xml Rec2100HlgFull-Part2.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Rec2100HlgFull-Part3.xml Rec2100HlgFull-Part3.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-D50_2deg-Part1.xml Spec400_10_700-D50_2deg-Part1.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-D93_2deg-Part2.xml Spec400_10_700-D93_2deg-Part2.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml XYZ_float-D65_2deg-Part1.xml    XYZ_float-D65_2deg-Part1.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml XYZ_float-IllumA_2deg-Part2.xml XYZ_float-IllumA_2deg-Part2.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml XYZ_int-D65_2deg-Part1.xml      XYZ_int-D65_2deg-Part1.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml XYZ_int-IllumA_2deg-Part2.xml   XYZ_int-IllumA_2deg-Part2.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@echo off
:end_ICS

cd ..\Named || exit /b 1
if /i not "%~1"=="clean" goto do_Named
del /F/Q *.icc 2>NUL:
goto end_Named
:do_Named
@echo on
iccFromXml FluorescentNamedColor.xml FluorescentNamedColor.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml NamedColor.xml NamedColor.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml NamedColorSilverOverGray.xml NamedColorSilverOverGray.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml SparseMatrixNamedColor.xml SparseMatrixNamedColor.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml SparseMatrixNamedColorTint.xml SparseMatrixNamedColorTint.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml NamedColorV4.xml NamedColorV4.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@echo off
:end_Named

cd ..\mcs || exit /b 1
if /i not "%~1"=="clean" goto do_mcs
del /F/Q *.icc 2>NUL:
goto end_mcs
:do_mcs
@echo on
iccFromXml 17ChanWithSpots-MVIS.xml 17ChanWithSpots-MVIS.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml 18ChanWithSpots-MVIS.xml 18ChanWithSpots-MVIS.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml 6ChanSelect-MID.xml 6ChanSelect-MID.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@echo off
:end_mcs

cd ..\Overprint || exit /b 1
if /i not "%~1"=="clean" goto do_Overprint
del /F/Q *.icc 2>NUL:
goto end_Overprint
:do_Overprint
@echo on
iccFromXml 17ChanPart1.xml 17ChanPart1.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@echo off
:end_Overprint

cd ..\mcs\Flexo-CMYKOGP || exit /b 1
if /i not "%~1"=="clean" goto do_Flexo-CMYKOGP
del /F/Q *.icc 2>NUL:
goto end_Flexo-CMYKOGP
:do_Flexo-CMYKOGP
@echo on
iccFromXml 4ChanSelect-MID.xml 4ChanSelect-MID.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml 4ChanLink-MLNK.xml 4ChanLink-MLNK.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml 7ChanSelect-MID.xml 7ChanSelect-MID.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml CGYK-SelectMID.xml  CGYK-SelectMID.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml CMPK-SelectMID.xml  CMPK-SelectMID.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml CMYK-SelectMID.xml  CMYK-SelectMID.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml CMYKOGP-MVIS-Smooth.xml CMYKOGP-MVIS-Smooth.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml OMYK-SelectMID.xml  OMYK-SelectMID.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@echo off
:end_Flexo-CMYKOGP

cd ..\..\PCC || exit /b 1
if /i not "%~1"=="clean" goto do_PCC
del /F/Q *.icc 2>NUL:
del /F/Q CustomObservers\Cat*Lab-D*_2deg.icc CustomObservers\Lab2015-D*_2deg.icc 2>NUL
goto end_PCC
:do_PCC
@echo on
iccFromXml Lab_float-D50_2deg.xml Lab_float-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Lab_float-D93_2deg-MAT.xml Lab_float-D93_2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Lab_int-D50_2deg.xml Lab_int-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Lab_int-D65_2deg-MAT.xml Lab_int-D65_2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Lab_int-IllumA_2deg-MAT.xml Lab_int-IllumA_2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec380_10_730-D50_2deg.xml Spec380_10_730-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec380_10_730-D65_2deg-MAT.xml Spec380_10_730-D65_2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml ReverseBands.xml ReverseBands.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec380_1_780-D50_2deg.xml Spec380_1_780-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec380_5_780-D50_2deg.xml Spec380_5_780-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-B_2deg-Abs.xml Spec400_10_700-B_2deg-Abs.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-B_2deg-CAM.xml Spec400_10_700-B_2deg-CAM.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-B_2deg-CAT02.xml Spec400_10_700-B_2deg-CAT02.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-B_2deg-MAT.xml Spec400_10_700-B_2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-D50_10deg-Abs.xml Spec400_10_700-D50_10deg-Abs.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-D50_10deg-MAT.xml Spec400_10_700-D50_10deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-D50_20yo2deg-MAT.xml Spec400_10_700-D50_20yo2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-D50_2deg-Abs.xml Spec400_10_700-D50_2deg-Abs.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-D50_2deg.xml Spec400_10_700-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-D50_40yo2deg-MAT.xml Spec400_10_700-D50_40yo2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-D50_60yo2deg-MAT.xml Spec400_10_700-D50_60yo2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-D50_80yo2deg-MAT.xml Spec400_10_700-D50_80yo2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-D65_10deg-Abs.xml Spec400_10_700-D65_10deg-Abs.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-D65_10deg-MAT.xml Spec400_10_700-D65_10deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-D65_20yo2deg-MAT.xml Spec400_10_700-D65_20yo2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-D65_2deg-Abs.xml Spec400_10_700-D65_2deg-Abs.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-D65_2deg-MAT.xml Spec400_10_700-D65_2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-D65_40yo2deg-MAT.xml Spec400_10_700-D65_40yo2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-D65_60yo2deg-MAT.xml Spec400_10_700-D65_60yo2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-D65_80yo2deg-MAT.xml Spec400_10_700-D65_80yo2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-D93_10deg-Abs.xml Spec400_10_700-D93_10deg-Abs.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-D93_10deg-MAT.xml Spec400_10_700-D93_10deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-D93_2deg-Abs.xml Spec400_10_700-D93_2deg-Abs.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-D93_2deg-MAT.xml Spec400_10_700-D93_2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-DB_2deg-Abs.xml Spec400_10_700-DB_2deg-Abs.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-DB_2deg-CAT02.xml Spec400_10_700-DB_2deg-CAT02.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-DB_2deg-MAT.xml Spec400_10_700-DB_2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-DG_2deg-Abs.xml Spec400_10_700-DG_2deg-Abs.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-DG_2deg-CAT02.xml Spec400_10_700-DG_2deg-CAT02.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-DG_2deg-MAT.xml Spec400_10_700-DG_2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-DR_2deg-Abs.xml Spec400_10_700-DR_2deg-Abs.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-DR_2deg-CAT02.xml Spec400_10_700-DR_2deg-CAT02.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-DR_2deg-MAT.xml Spec400_10_700-DR_2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-F11_2deg-CAT.xml Spec400_10_700-F11_2deg-CAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-F11_2deg-MAT.xml Spec400_10_700-F11_2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-G_2deg-Abs.xml Spec400_10_700-G_2deg-Abs.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-G_2deg-CAT02.xml Spec400_10_700-G_2deg-CAT02.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-G_2deg-MAT.xml Spec400_10_700-G_2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-IllumA_10deg-Abs.xml Spec400_10_700-IllumA_10deg-Abs.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-IllumA_10deg-MAT.xml Spec400_10_700-IllumA_10deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-IllumA_2deg-Abs.xml Spec400_10_700-IllumA_2deg-Abs.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-IllumA_2deg-CAT.xml Spec400_10_700-IllumA_2deg-CAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-IllumA_2deg-MAT.xml Spec400_10_700-IllumA_2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-N_2deg-Abs.xml Spec400_10_700-N_2deg-Abs.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-N_2deg-CAT02.xml Spec400_10_700-N_2deg-CAT02.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-N_2deg-MAT.xml Spec400_10_700-N_2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-R1_2deg-Abs.xml Spec400_10_700-R1_2deg-Abs.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-R1_2deg-CAT02.xml Spec400_10_700-R1_2deg-CAT02.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-R1_2deg-MAT.xml Spec400_10_700-R1_2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-R2_2deg-Abs.xml Spec400_10_700-R2_2deg-Abs.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-R2_2deg-CAT02.xml Spec400_10_700-R2_2deg-CAT02.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-R2_2deg-MAT.xml Spec400_10_700-R2_2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-Y_2deg-Abs.xml Spec400_10_700-Y_2deg-Abs.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-Y_2deg-CAT02.xml Spec400_10_700-Y_2deg-CAT02.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spec400_10_700-Y_2deg-MAT.xml Spec400_10_700-Y_2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml XYZ_float-D50_2deg.xml XYZ_float-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml XYZ_float-D65_2deg-MAT.xml XYZ_float-D65_2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml XYZ_int-D50_2deg.xml XYZ_int-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml XYZ_int-D65_2deg-MAT-Lvl2.xml XYZ_int-D65_2deg-MAT-Lvl2.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml XYZ_int-D65_2deg-MAT.xml XYZ_int-D65_2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@echo off
:end_PCC

cd ..\SpecRef || exit /b 1
if /i not "%~1"=="clean" goto do_SpecRef
del /F/Q *.icc 2>NUL:
goto end_SpecRef
:do_SpecRef
@echo on
iccFromXml argbRef.xml argbRef.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml SixChanCameraRef.xml SixChanCameraRef.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml SixChanInputRef.xml  SixChanInputRef.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml srgbRef.xml srgbRef.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml RefDecC.xml RefDecC.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml RefDecH.xml RefDecH.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml RefIncW.xml RefIncW.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@echo off
REM RefEstimationImport.xml is not a standalone XML file
:end_SpecRef

cd .. || exit /b 1

cd HDR || exit /b 1
if /i not "%~1"=="clean" goto do_HDR
del /F/Q *.icc 2>NUL:
goto end_HDR
:do_HDR
REM #2328: HDR\mkprofiles.bat already builds exactly these ten profiles, so call it
REM rather than keeping a second copy of the same command list here -- a duplicate
REM list drifts silently and leaves the QA profile manifest short a profile or a
REM manifest row depending on which copy was edited. CALL is required: invoking a
REM .bat without it transfers control and never returns to this script.
@echo on
call .\mkprofiles.bat
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@echo off
:end_HDR

cd .. || exit /b 1

REM ICC v2 LUT, matrix/TRC and gray TRC profiles.
cd V2 || exit /b 1
if /i not "%~1"=="clean" goto do_V2
del /F/Q *.icc 2>NUL:
goto end_V2
:do_V2
@echo on
iccFromXml v2CmykLut16.xml v2CmykLut16.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml v2RgbLut8.xml v2RgbLut8.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml v2RgbMatrixTRC.xml v2RgbMatrixTRC.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml v2GrayTRC.xml v2GrayTRC.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml v2GrayTRCLab.xml v2GrayTRCLab.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@echo off
:end_V2

cd .. || exit /b 1

REM Additional authored XML and JSON profiles used by the Unix coverage run.
if /i not "%~1"=="clean" goto do_Authored
for %%F in (
  Named\NamedColorSilverOverGray-json.icc
  Format\generated-acs-bookends-json.icc
  Format\generated-compressed-text-json.icc
  Format\generated-dict-localization-json.icc
  Format\generated-format-feature-json.icc
  Format\generated-metadata-numeric-json.icc
  Format\generated-response-curve-json.icc
  Format\generated-sequence-metadata-json.icc
  Format\generated-acs-bookends-xml.icc
  Format\generated-compressed-text-xml.icc
  Format\generated-dict-localization-xml.icc
  Format\generated-format-feature-xml.icc
  Format\generated-metadata-numeric-xml.icc
  Format\generated-response-curve-xml.icc
  Format\generated-sequence-metadata-xml.icc
  Format\generated-u16fixed16-xml-precision.icc
  CLUT\nonlinear15-json.icc
  CLUT\generated-avx2-3d-8.icc
  CLUT\generated-avx2-3d-9.icc
  CLUT\generated-avx2-3d-11.icc
  CLUT\generated-avx2-3d-14.icc
  CLUT\generated-avx2-3d-15.icc
  Display\Rec2100HlgFullCC.icc
  Display\Rec2100HlgFullNC.icc
  PCC\CustomLab_int-D65_2deg.icc
  PCC\CustomObserverLab_int-D65_2deg.icc
  PCC\CustomObservers\Cat1Lab-D50_2deg.icc
  PCC\CustomObservers\Cat1Lab-D65_2deg.icc
  PCC\CustomObservers\Cat2Lab-D50_2deg.icc
  PCC\CustomObservers\Cat2Lab-D65_2deg.icc
  PCC\CustomObservers\Cat3Lab-D50_2deg.icc
  PCC\CustomObservers\Cat3Lab-D65_2deg.icc
  PCC\CustomObservers\Cat4Lab-D50_2deg.icc
  PCC\CustomObservers\Cat4Lab-D65_2deg.icc
  PCC\CustomObservers\Cat5Lab-D50_2deg.icc
  PCC\CustomObservers\Cat5Lab-D65_2deg.icc
  PCC\CustomObservers\Cat6Lab-D50_2deg.icc
  PCC\CustomObservers\Cat6Lab-D65_2deg.icc
  PCC\CustomObservers\Cat7Lab-D50_2deg.icc
  PCC\CustomObservers\Cat7Lab-D65_2deg.icc
  PCC\CustomObservers\Cat8Lab-D50_2deg.icc
  PCC\CustomObservers\Cat8Lab-D65_2deg.icc
  PCC\CustomObservers\Cat9Lab-D50_2deg.icc
  PCC\CustomObservers\Cat9Lab-D65_2deg.icc
  PCC\CustomObservers\Cat10Lab-D50_2deg.icc
  PCC\CustomObservers\Cat10Lab-D65_2deg.icc
  PCC\CustomObservers\Lab2015-D50_2deg.icc
  PCC\CustomObservers\Lab2015-D65_2deg.icc
  Spectral\bispectral\generated-gray-bs0004.icc
  JsonCli\generated-sRGB-authored.icc
  CLUT\xclr-xyz.icc
) do if exist "%%F" del /F/Q "%%F"
goto end_Authored
:do_Authored
@echo on
iccFromJson Named\NamedColorSilverOverGray.json Named\NamedColorSilverOverGray-json.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson Format\acs-bookends-coverage.json Format\generated-acs-bookends-json.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson Format\compressed-text-coverage.json Format\generated-compressed-text-json.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson Format\dict-localization-coverage.json Format\generated-dict-localization-json.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson Format\format-feature-coverage.json Format\generated-format-feature-json.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson Format\metadata-numeric-coverage.json Format\generated-metadata-numeric-json.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson Format\response-curve-coverage.json Format\generated-response-curve-json.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson Format\sequence-metadata-coverage.json Format\generated-sequence-metadata-json.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Format\acs-bookends-coverage.xml Format\generated-acs-bookends-xml.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Format\compressed-text-coverage.xml Format\generated-compressed-text-xml.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Format\dict-localization-coverage.xml Format\generated-dict-localization-xml.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Format\format-feature-coverage.xml Format\generated-format-feature-xml.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Format\metadata-numeric-coverage.xml Format\generated-metadata-numeric-xml.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Format\response-curve-coverage.xml Format\generated-response-curve-xml.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Format\sequence-metadata-coverage.xml Format\generated-sequence-metadata-xml.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Format\u16fixed16-xml-precision-coverage.xml Format\generated-u16fixed16-xml-precision.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson CLUT\nonlinear15.json CLUT\nonlinear15-json.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml CLUT\avx2-3d-8-output.xml CLUT\generated-avx2-3d-8.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml CLUT\avx2-3d-9-output.xml CLUT\generated-avx2-3d-9.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml CLUT\avx2-3d-11-output.xml CLUT\generated-avx2-3d-11.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml CLUT\avx2-3d-14-output.xml CLUT\generated-avx2-3d-14.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml CLUT\avx2-3d-15-output.xml CLUT\generated-avx2-3d-15.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Display\Rec2100HlgFullCC.xml Display\Rec2100HlgFullCC.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Display\Rec2100HlgFullNC.xml Display\Rec2100HlgFullNC.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomLab_int-D65_2deg.xml PCC\CustomLab_int-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObserverLab_int-D65_2deg.xml PCC\CustomObserverLab_int-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat1Lab-D50_2deg.xml PCC\CustomObservers\Cat1Lab-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat1Lab-D65_2deg.xml PCC\CustomObservers\Cat1Lab-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat2Lab-D50_2deg.xml PCC\CustomObservers\Cat2Lab-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat2Lab-D65_2deg.xml PCC\CustomObservers\Cat2Lab-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat3Lab-D50_2deg.xml PCC\CustomObservers\Cat3Lab-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat3Lab-D65_2deg.xml PCC\CustomObservers\Cat3Lab-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat4Lab-D50_2deg.xml PCC\CustomObservers\Cat4Lab-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat4Lab-D65_2deg.xml PCC\CustomObservers\Cat4Lab-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat5Lab-D50_2deg.xml PCC\CustomObservers\Cat5Lab-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat5Lab-D65_2deg.xml PCC\CustomObservers\Cat5Lab-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat6Lab-D50_2deg.xml PCC\CustomObservers\Cat6Lab-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat6Lab-D65_2deg.xml PCC\CustomObservers\Cat6Lab-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat7Lab-D50_2deg.xml PCC\CustomObservers\Cat7Lab-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat7Lab-D65_2deg.xml PCC\CustomObservers\Cat7Lab-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat8Lab-D50_2deg.xml PCC\CustomObservers\Cat8Lab-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat8Lab-D65_2deg.xml PCC\CustomObservers\Cat8Lab-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat9Lab-D50_2deg.xml PCC\CustomObservers\Cat9Lab-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat9Lab-D65_2deg.xml PCC\CustomObservers\Cat9Lab-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat10Lab-D50_2deg.xml PCC\CustomObservers\Cat10Lab-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat10Lab-D65_2deg.xml PCC\CustomObservers\Cat10Lab-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Lab2015-D50_2deg.xml PCC\CustomObservers\Lab2015-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Lab2015-D65_2deg.xml PCC\CustomObservers\Lab2015-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spectral\bispectral\gray-bs0004.xml Spectral\bispectral\generated-gray-bs0004.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson sRGB_v4_ICC_preference.json JsonCli\generated-sRGB-authored.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson CLUT\xclr-xyz.json CLUT\xclr-xyz.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@echo off
:end_Authored

if /i "%~1"=="clean" (
  for %%F in (
    Cube\generated-sRGB-v4.cube
    Cube\generated-sRGB-v4.cube.icc
    Cube\generated-sRGB-v4-link.icc
    Cube\generated-sRGB-v5-link.icc
    Cube\generated-domain.icc
    Cube\generated-input-range.icc
    Cube\generated-underflow-samples.icc
    Cube\generated-range.cube
    Cube\generated-range.icc
    Cube\generated-xclr-in.icc
    Cube\generated-xclr-out.icc
    Cube\generated-xclr-xyz.icc
    Cube\generated-xclr-in-v5.icc
    Cube\generated-xclr-out-v5.icc
    Cube\generated-linear.cube
    Cube\generated-tetra.cube
    Cube\generated-argbCalc.cube
    Cube\generated-argbCalc-json.cube
    Cube\generated-argbCalc.icc
  ) do if exist "%%F" del /F/Q "%%F"
)

set /a count=0 >nul
for /r %%F in (*.icc) do set /a count+=1 >nul
if /i "%~1"=="clean" (
  echo ICC files after clean: %count%
) else (
  echo ICC files: %count%
)
exit /b 0
