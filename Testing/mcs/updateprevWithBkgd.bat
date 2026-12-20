iccFromXml 6ChanSelect-MID.xml 6ChanSelect-MID.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml 18ChanWithSpots-MVIS.xml 18ChanWithSpots-MVIS.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyProfiles -threads 0 CMYKSS-Numbered-Overprint.tif prev.tif 1 0 1 0 1 6ChanSelect-MID.icc 0 -ENV:bkgX 0.4014 -ENV:bkgY 0.2391 -ENV:bkgZ 0.0272 18ChanWithSpots-MVIS.icc 0 ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
