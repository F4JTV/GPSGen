@echo off
rem ---------------------------------------------------------------------------
rem Builds GPSGen for Windows and the Inno Setup installer.
rem
rem Run from the "x64 Native Tools Command Prompt for VS 2022".
rem   QTDIR           Qt for MSVC, e.g. C:\Qt\6.8.3\msvc2022_64
rem   HACKRF_DLL_DIR  folder with hackrf.dll and libusb-1.0.dll (and the
rem                   pthread DLL if your hackrf.dll needs one), e.g. the
rem                   bin folder of PothosSDR or of an existing SARGen install
rem   INNO_SETUP      ISCC.exe (default: Inno Setup 6 in Program Files (x86))
rem
rem Output: build-windows\dist (portable folder) and build-windows\installer
rem ---------------------------------------------------------------------------
setlocal EnableExtensions

if "%QTDIR%"=="" set "QTDIR=C:\Qt\6.8.3\msvc2022_64"
if "%HACKRF_DLL_DIR%"=="" set "HACKRF_DLL_DIR=C:\Program Files\PothosSDR\bin"
if "%INNO_SETUP%"=="" set "INNO_SETUP=C:\Program Files (x86)\Inno Setup 6\ISCC.exe"

set "SRC=%~dp0..\.."
for %%i in ("%SRC%") do set "SRC=%%~fi"
set "BUILD=%SRC%\build-windows"
set "DIST=%BUILD%\dist"
set "VERSION=1.0.2"

if not exist "%QTDIR%\bin\windeployqt.exe" (
    echo ERROR: Qt not found in %QTDIR% - set QTDIR.
    exit /b 1
)
where cl >nul 2>nul || (
    echo ERROR: run this script from the x64 Native Tools Command Prompt for VS.
    exit /b 1
)

echo.
echo ==^> Configuring
cmake -S "%SRC%" -B "%BUILD%" -G Ninja -DCMAKE_BUILD_TYPE=Release ^
      -DCMAKE_PREFIX_PATH="%QTDIR%" -DGPSGEN_BUILD_TESTS=OFF || goto :error

echo.
echo ==^> Building
cmake --build "%BUILD%" || goto :error

echo.
echo ==^> Deploying Qt
if exist "%DIST%" rmdir /s /q "%DIST%"
mkdir "%DIST%" || goto :error
copy /y "%BUILD%\gpsgen.exe" "%DIST%\" >nul || goto :error
"%QTDIR%\bin\windeployqt.exe" --release --qmldir "%SRC%\qml" --no-translations ^
      --no-system-d3d-compiler --no-opengl-sw "%DIST%\gpsgen.exe" || goto :error

echo.
echo ==^> Adding libhackrf
for %%f in (hackrf.dll libusb-1.0.dll pthreadVC2.dll pthreadVC3.dll) do (
    if exist "%HACKRF_DLL_DIR%\%%f" copy /y "%HACKRF_DLL_DIR%\%%f" "%DIST%\" >nul
)
if not exist "%DIST%\hackrf.dll" (
    echo WARNING: hackrf.dll not found in "%HACKRF_DLL_DIR%".
    echo          GPSGen will start but cannot transmit until hackrf.dll and
    echo          libusb-1.0.dll are placed next to gpsgen.exe.
)
copy /y "%SRC%\LICENSE" "%DIST%\LICENSE.txt" >nul
copy /y "%SRC%\THIRD_PARTY_NOTICES.md" "%DIST%\THIRD_PARTY_NOTICES.md" >nul
copy /y "%SRC%\README.md" "%DIST%\README.md" >nul

echo.
echo ==^> Building the installer
if not exist "%INNO_SETUP%" (
    echo Inno Setup not found: skipping the installer. Portable build in %DIST%
    goto :done
)
"%INNO_SETUP%" /Q /DSourceDir="%DIST%" /DAppVersion=%VERSION% /DOutputDir="%BUILD%\installer" ^
      "%~dp0gpsgen.iss" || goto :error
echo Installer: %BUILD%\installer\GPSGen-%VERSION%-setup.exe

:done
echo.
echo Done.
exit /b 0

:error
echo.
echo BUILD FAILED (error %errorlevel%)
exit /b 1
