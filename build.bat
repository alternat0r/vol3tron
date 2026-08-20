@echo off
setlocal enabledelayedexpansion

rem Builds Vol3tron.sln from the command line, without opening the VS IDE.
rem Usage:
rem   build.bat                 -> Release|x64 build
rem   build.bat Debug           -> Debug|x64 build
rem   build.bat Release rebuild -> clean rebuild of Release|x64

set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Release"

set "TARGET=Build"
if /I "%~2"=="rebuild" set "TARGET=Rebuild"
if /I "%~2"=="clean" set "TARGET=Clean"

set "SCRIPT_DIR=%~dp0"
set "SOLUTION=%SCRIPT_DIR%Vol3tron.sln"

if not exist "%SOLUTION%" (
    echo [build.bat] Could not find %SOLUTION%
    exit /b 1
)

rem --- Locate MSBuild ---------------------------------------------------
set "MSBUILD="

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -prerelease -products * -requires Microsoft.Component.MSBuild -find MSBuild\**\Bin\MSBuild.exe`) do (
        set "MSBUILD=%%i"
    )
)

if "%MSBUILD%"=="" (
    rem Fallback: common install locations for VS2019/2022 if vswhere is missing.
    for %%P in (
        "%ProgramFiles%\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe"
        "%ProgramFiles%\Microsoft Visual Studio\2022\Professional\MSBuild\Current\Bin\MSBuild.exe"
        "%ProgramFiles%\Microsoft Visual Studio\2022\Enterprise\MSBuild\Current\Bin\MSBuild.exe"
        "%ProgramFiles(x86)%\Microsoft Visual Studio\2019\Community\MSBuild\Current\Bin\MSBuild.exe"
        "%ProgramFiles(x86)%\Microsoft Visual Studio\2019\Professional\MSBuild\Current\Bin\MSBuild.exe"
        "%ProgramFiles(x86)%\Microsoft Visual Studio\2019\Enterprise\MSBuild\Current\Bin\MSBuild.exe"
    ) do (
        if exist %%P (
            set "MSBUILD=%%~P"
        )
    )
)

if "%MSBUILD%"=="" (
    echo [build.bat] Could not find MSBuild.exe. Install "Desktop development with C++"
    echo [build.bat] and the MFC/ATL components for Visual Studio 2019 or later.
    exit /b 1
)

echo [build.bat] Using MSBuild: %MSBUILD%
echo [build.bat] %TARGET% %CONFIG%^|x64
echo.

"%MSBUILD%" "%SOLUTION%" /t:%TARGET% /p:Configuration=%CONFIG% /p:Platform=x64 /m /v:minimal /nologo
set "RESULT=%ERRORLEVEL%"

echo.
if not "%RESULT%"=="0" (
    echo [build.bat] Build FAILED with exit code %RESULT%.
    exit /b %RESULT%
)

if /I "%TARGET%"=="Clean" (
    echo [build.bat] Clean finished.
    exit /b 0
)

echo [build.bat] Build succeeded: %SCRIPT_DIR%bin\x64\%CONFIG%\Vol3tron.exe
exit /b 0
