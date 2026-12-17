@echo off
setlocal
if "%~1"=="" exit /b 2
set "SRC=%~dp0"
pushd "%~f1" || exit /b 1
cl /nologo /std:c++17 /EHsc /O2 /MT /utf-8 /LD /DNOMINMAX /FI"%SRC%RuntimeCompat.h" /D_WIN32_WINNT=0x0A00 /DLMXXF_NR_RUNTIME_EXPORTS /I Lmxxf/include /I Lmxxf/src /I Lmxxf/Development/HIP Lmxxf/src/LmxxfNrRuntime.cpp d3d12.lib dxgi.lib d3dcompiler.lib dxguid.lib user32.lib /link /OUT:LmxxfNrRuntime.dll || exit /b 1
popd
