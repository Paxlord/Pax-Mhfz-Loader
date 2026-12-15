@echo off
setlocal

set ROOT=%~dp0
set SRC=%ROOT%Pax-Mhfz-Loader
set OUT=%ROOT%build

for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set VSDIR=%%i
call "%VSDIR%\VC\Auxiliary\Build\vcvars32.bat" >nul

if not exist "%OUT%" mkdir "%OUT%"

cl /nologo /MP /O2 /Oi /Gy /GL /MD /Zi /EHsc /std:c++17 /permissive- /sdl /W3 ^
	/DWIN32 /DNDEBUG /D_WINDOWS /D_USRDLL /D_MBCS ^
	/I"%SRC%\include" /Fo"%OUT%\\" /Fd"%OUT%\\" ^
	"%SRC%\dllmain.cpp" "%SRC%\ModManager.cpp" "%SRC%\imgui_injection.cpp" "%SRC%\imgui_impl_dx8.cpp" ^
	"%SRC%\log.cpp" "%SRC%\crash.cpp" "%SRC%\patch.cpp" "%SRC%\settings.cpp" "%SRC%\mod_options.cpp" ^
	"%SRC%\imgui\imgui.cpp" "%SRC%\imgui\imgui_draw.cpp" "%SRC%\imgui\imgui_tables.cpp" "%SRC%\imgui\imgui_widgets.cpp" ^
	"%SRC%\imgui\imgui_impl_dx9.cpp" "%SRC%\imgui\imgui_impl_win32.cpp" ^
	"%SRC%\minhook\hook.c" "%SRC%\minhook\buffer.c" "%SRC%\minhook\trampoline.c" "%SRC%\minhook\hde\hde32.c" ^
	/link /DLL /DEBUG /LTCG /OPT:REF /OPT:ICF /OUT:"%OUT%\pax.dll" /PDB:"%OUT%\pax.pdb" user32.lib
if errorlevel 1 exit /b 1
