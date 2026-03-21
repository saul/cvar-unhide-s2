@echo off
setlocal

set "MSVC=C:\Program Files (x86)\Microsoft Visual Studio\2017\BuildTools\VC\Tools\MSVC\14.16.27023"
set "WINSDK_INC=C:\Program Files (x86)\Windows Kits\10\Include\10.0.17763.0"
set "WINSDK_LIB=C:\Program Files (x86)\Windows Kits\10\Lib\10.0.17763.0"
set "PATH=%MSVC%\bin\Hostx64\x64;%PATH%"

set CL_FLAGS=/nologo /c /O2 /MT /EHsc /W3 /std:c++17 /DWIN32 /DCOMPILER_MSVC /DCOMPILER_MSVC64 /D_CRT_NO_VA_START_VALIDATION /DNDEBUG /D_WINDOWS /D_USRDLL /DSERVERPLUGIN_SAUL_EXPORTS
set INCLUDES=/I"sdk\public\tier1" /I"sdk\public\tier0" /I"sdk\public" /I"%MSVC%\include" /I"%WINSDK_INC%\ucrt" /I"%WINSDK_INC%\um" /I"%WINSDK_INC%\shared"

if not exist build mkdir build
if not exist addons\bin\win64 mkdir addons\bin\win64

echo [1/4] Compiling main.cpp
cl.exe %CL_FLAGS% %INCLUDES% /Fobuild\main.obj main.cpp
if errorlevel 1 exit /b 1

echo [2/4] Compiling cvars.cpp
cl.exe %CL_FLAGS% %INCLUDES% /Fobuild\cvars.obj cvars.cpp
if errorlevel 1 exit /b 1

echo [3/4] Compiling convar.cpp
cl.exe %CL_FLAGS% %INCLUDES% /Fobuild\convar.obj sdk\tier1\convar.cpp
if errorlevel 1 exit /b 1

echo [4/4] Compiling generichash.cpp
cl.exe %CL_FLAGS% %INCLUDES% /Fobuild\generichash.obj sdk\tier1\generichash.cpp
if errorlevel 1 exit /b 1

echo [5/5] Linking server.dll
link.exe /nologo /DLL /OUT:addons\bin\win64\server.dll build\main.obj build\cvars.obj build\convar.obj build\generichash.obj /LIBPATH:"sdk\lib\public\win64" /LIBPATH:"%MSVC%\lib\x64" /LIBPATH:"%WINSDK_LIB%\ucrt\x64" /LIBPATH:"%WINSDK_LIB%\um\x64" tier0.lib kernel32.lib user32.lib
if errorlevel 1 exit /b 1

echo BUILD SUCCEEDED
