@echo off
setlocal
cd /d "%~dp0"

rem Qt 5.9.9 was built with this exact MinGW. Keep it, and keep Git's sh.exe
rem off PATH so the MinGW Makefiles generator does not refuse to run.
for /f "delims=" %%I in ('where cmake 2^>nul') do (
    set "CMAKE_EXE=%%I"
    goto :foundcmake
)
echo cmake was not found on PATH.
pause
exit /b 1

:foundcmake
for %%I in ("%CMAKE_EXE%") do set "CMAKE_DIR=%%~dpI"
set "PATH=%CMAKE_DIR%;C:\Qt\Tools\mingw530_32\bin;C:\Qt\5.9.9\mingw53_32\bin;%SystemRoot%\system32;%SystemRoot%"

echo Building Aether...
"%CMAKE_EXE%" -S "%~dp0." -B "%~dp0build" -G "MinGW Makefiles" ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_PREFIX_PATH=C:/Qt/5.9.9/mingw53_32 ^
  -DCMAKE_C_COMPILER=C:/Qt/Tools/mingw530_32/bin/gcc.exe ^
  -DCMAKE_CXX_COMPILER=C:/Qt/Tools/mingw530_32/bin/g++.exe ^
  -DCMAKE_MAKE_PROGRAM=C:/Qt/Tools/mingw530_32/bin/mingw32-make.exe
if errorlevel 1 goto :fail

"%CMAKE_EXE%" --build "%~dp0build" --parallel 4
if errorlevel 1 goto :fail

echo Running physics self-tests...
"%~dp0build\aether_tests.exe"
if errorlevel 1 goto :fail

echo Deploying Qt runtime...
"C:\Qt\5.9.9\mingw53_32\bin\windeployqt.exe" --release --compiler-runtime --no-translations "%~dp0build\aether.exe"
if errorlevel 1 goto :fail

echo Launching Aether...
start "" "%~dp0build\aether.exe"
exit /b 0

:fail
echo.
echo Build failed.
pause
exit /b 1
