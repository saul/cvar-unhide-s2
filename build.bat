@echo off
setlocal

set "config=Release"
if not "%~1"=="" set "config=%~1"
if /i not "%config%"=="Debug" if /i not "%config%"=="Release" (
    echo Usage: build.bat [Debug^|Release]
    exit /b 2
)

set "vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "msbuild="
if exist "%vswhere%" for /f "usebackq delims=" %%I in (`"%vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find MSBuild\Current\Bin\amd64\MSBuild.exe`) do set "msbuild=%%I"
if not defined msbuild (
    echo Install Visual Studio with the MSVC v143 x64 toolset and a Windows SDK.
    exit /b 1
)

pushd "%~dp0"
if not exist sdk\tier0_perproject\convar.cpp (
    echo Run git submodule update --init first.
    popd
    exit /b 1
)
"%msbuild%" cvar-unhide-s2.vcxproj -nologo -m -v:minimal "-p:Configuration=%config%" -p:Platform=x64
set "result=%errorlevel%"
popd
exit /b %result%
