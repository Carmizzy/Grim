@echo off
rem Builds the release game and puts a playable copy in out\Grim: grim.exe and
rem its assets folder, nothing else needed. Copy or zip that folder to play it
rem anywhere. Run from anywhere (double-click is fine); needs Visual Studio
rem with the C++ workload. Reuses the raylib a Visual Studio build already
rem downloaded, if there is one, so it can build offline.
setlocal
cd /d "%~dp0.."

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" ( echo Visual Studio not found. & goto fail )
set "VS="
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -prerelease -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS ( echo Visual Studio's C++ tools not found. & goto fail )
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || goto fail

set "RAYLIB="
for %%d in (x64-release x64-debug) do if not defined RAYLIB if exist "out\build\%%d\_deps\raylib-src\src\raylib.h" set "RAYLIB=-DFETCHCONTENT_SOURCE_DIR_RAYLIB=%CD:\=/%/out/build/%%d/_deps/raylib-src"

echo Building the game (release)...
cmake --preset x64-release %RAYLIB% || goto fail
cmake --build out\build\x64-release --target grim || goto fail

echo Putting it together in out\Grim...
if exist out\Grim rmdir /s /q out\Grim
mkdir out\Grim || goto fail
copy /y out\build\x64-release\grim.exe out\Grim\ >nul || goto fail
robocopy assets out\Grim\assets /e /njh /njs /ndl /nfl /np >nul
if errorlevel 8 goto fail

echo.
echo Done: out\Grim\grim.exe
exit /b 0

:fail
echo.
echo The build failed (see above).
exit /b 1
