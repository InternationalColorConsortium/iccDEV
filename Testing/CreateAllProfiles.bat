@echo off
:: Auto-call path.bat if present alongside this script (for standalone bundles)
if exist "%~dp0path.bat" call "%~dp0path.bat"
where iccFromXml
if not "%1"=="clean" goto do_begin
echo CLEANING!
:do_begin

cd Calc
if not "%1"=="clean" goto do_Calc
del /F/Q *.icc 2>NUL:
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

cd ..\CalcTest
if not "%1"=="clean" goto do_CalcTest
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

cd ..\CMYK-3DLUTs
if not "%1"=="clean" goto do_CMYK-3DLUTs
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

cd ..\Display
if not "%1"=="clean" goto do_Display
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

cd ..\Encoding
if not "%1"=="clean" goto do_Encoding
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

cd ..\ICS
if not "%1"=="clean" goto do_ICS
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

cd ..\Named
if not "%1"=="clean" goto do_Named
del /F/Q *.icc 2>NUL:
goto end_Named
:do_Named
@echo on
iccFromXml FluorescentNamedColor.xml FluorescentNamedColor.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml NamedColor.xml NamedColor.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml SparseMatrixNamedColor.xml SparseMatrixNamedColor.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml SparseMatrixNamedColorTint.xml SparseMatrixNamedColorTint.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml NamedColorV4.xml NamedColorV4.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@echo off
:end_Named

cd ..\mcs
if not "%1"=="clean" goto do_mcs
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

cd ..\Overprint
if not "%1"=="clean" goto do_Overprint
del /F/Q *.icc 2>NUL:
goto end_Overprint
:do_Overprint
@echo on
iccFromXml 17ChanPart1.xml 17ChanPart1.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@echo off
:end_Overprint

cd ..\mcs\Flexo-CMYKOGP
if not "%1"=="clean" goto do_Flexo-CMYKOGP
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

cd ..\..\PCC
if not "%1"=="clean" goto do_PCC
del /F/Q *.icc 2>NUL:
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

cd ..\SpecRef
if not "%1"=="clean" goto do_SpecRef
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

cd ..

cd HDR
if not "%1"=="clean" goto do_HDR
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

cd ..

REM Issue #1883: before these, the corpus held no ICC v2 profile at all -- a clean
REM checkout's 210 profiles are 208 v5 and 2 v4, with no 'mft2' or 'mft1' tag
REM anywhere -- so the v2 legacy Lab encoding path was exercised by nothing. These three cover
REM the v2 shapes that path depends on: lut16Type ('mft2', which is what selects
REM UseLegacyPCS), lut8Type ('mft1'), and the matrix/TRC form most real v2 display
REM profiles take.
cd V2
if not "%1"=="clean" goto do_V2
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

cd ..
