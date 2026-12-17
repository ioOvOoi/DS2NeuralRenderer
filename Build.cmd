@echo off
setlocal
if "%~1"=="" exit /b 2
set "LAB=%~f1"
set "MH=%LAB%\minhook-1.3.4"
set "SRC=%~dp0"
if not exist "%LAB%\Build" mkdir "%LAB%\Build"
pushd "%LAB%\Build" || exit /b 1
cl /nologo /O2 /utf-8 /I"%MH%\include" /c "%MH%\src\buffer.c" "%MH%\src\hook.c" "%MH%\src\trampoline.c" "%MH%\src\hde\hde64.c" || exit /b 1
cl /nologo /std:c++20 /O2 /EHsc /utf-8 /LD /I"%MH%\include" /I"%LAB%\Lmxxf\include" "%SRC%Renderer.cpp" "%SRC%Bridge.cpp" buffer.obj hook.obj trampoline.obj hde64.obj user32.lib /link /DEF:"%SRC%Bridge.def" /OUT:amd_fidelityfx_loader_dx12.dll || exit /b 1
popd
