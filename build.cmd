@echo off
chcp 65001 >nul
setlocal EnableExtensions
set "project=%~dp0"
if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" goto ready
set "locator=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%locator%" goto missing
set "vsroot="
for /f "tokens=*" %%I in ('"%locator%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath') do set "vsroot=%%I"
if not defined vsroot goto missing
call "%vsroot%\Common7\Tools\VsDevCmd.bat" -no_logo -arch=x64 -host_arch=x64
if errorlevel 1 exit /b 1
:ready
:newwork
set "work=%TEMP%\SipPet-build-%RANDOM%-%RANDOM%"
mkdir "%work%" 2>nul
if errorlevel 1 (
    if exist "%work%\" goto newwork
    exit /b 1
)
pushd "%project%src" || exit /b 1
rc /nologo /c65001 /fo "%work%\app.res" app.rc
set "status=%errorlevel%"
popd
if not "%status%"=="0" goto finish
pushd "%work%" || exit /b 1
cl /nologo /utf-8 /std:c++17 /W4 /O1 /GL /Gy /Gw /MT /GR- /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN ^
  "%project%src\app.cpp" "%project%src\rules.cpp" "%project%src\prefs.cpp" "%project%src\settings.cpp" "%project%src\sticker.cpp" "%project%src\sound.cpp" app.res ^
  /Fe:"%project%喝水啦.exe" /link /NOLOGO /SUBSYSTEM:WINDOWS /MANIFEST:NO /LTCG /INCREMENTAL:NO /OPT:REF /OPT:ICF ^
  /NODEFAULTLIB:libucrt.lib ucrt.lib user32.lib gdi32.lib gdiplus.lib msimg32.lib shlwapi.lib shell32.lib comdlg32.lib comctl32.lib ole32.lib windowscodecs.lib advapi32.lib wtsapi32.lib winmm.lib uxtheme.lib
set "status=%errorlevel%"
if not "%status%"=="0" goto leave
if /i not "%~1"=="test" goto leave
cl /nologo /utf-8 /std:c++17 /W4 /O1 /MT "%project%tests\rules_test.cpp" "%project%src\rules.cpp" /Fe:rules_test.exe
set "status=%errorlevel%"
if not "%status%"=="0" goto leave
rules_test.exe
set "status=%errorlevel%"
if not "%status%"=="0" goto leave
cl /nologo /utf-8 /std:c++17 /W4 /O1 /MT /DUNICODE /D_UNICODE "%project%tests\prefs_test.cpp" "%project%src\prefs.cpp" "%project%src\rules.cpp" /Fe:prefs_test.exe /link advapi32.lib /NODEFAULTLIB:libucrt.lib ucrt.lib
set "status=%errorlevel%"
if not "%status%"=="0" goto leave
prefs_test.exe
set "status=%errorlevel%"
if not "%status%"=="0" goto leave
cl /nologo /utf-8 /std:c++17 /W4 /O1 /MT "%project%tests\animation_test.cpp" /Fe:animation_test.exe
set "status=%errorlevel%"
if not "%status%"=="0" goto leave
animation_test.exe
set "status=%errorlevel%"
if not "%status%"=="0" goto leave
cl /nologo /utf-8 /std:c++17 /W4 /O1 /MT /DUNICODE /D_UNICODE "%project%tests\sticker_test.cpp" "%project%src\sticker.cpp" app.res /Fe:sticker_test.exe /link /NODEFAULTLIB:libucrt.lib ucrt.lib user32.lib gdi32.lib msimg32.lib ole32.lib windowscodecs.lib
set "status=%errorlevel%"
if not "%status%"=="0" goto leave
sticker_test.exe
set "status=%errorlevel%"
:leave
popd
:finish
for %%F in (app.res app.obj rules.obj prefs.obj settings.obj sticker.obj sound.obj rules_test.obj rules_test.exe prefs_test.obj prefs_test.exe animation_test.obj animation_test.exe sticker_test.obj sticker_test.exe) do if exist "%work%\%%F" del /q "%work%\%%F"
rmdir "%work%"
exit /b %status%
:missing
echo Install Visual Studio Build Tools with the C++ desktop workload and Windows SDK.
exit /b 1
