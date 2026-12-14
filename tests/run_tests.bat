@echo off
rem Builds and runs the core unit tests with the Visual Studio 2022 Build Tools (no game needed).
setlocal
cd /d "%~dp0.."
set "VSDEV=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat"
if not exist "%VSDEV%" (
    echo ERROR: Visual Studio 2022 Build Tools not found
    exit /b 1
)
call "%VSDEV%" -arch=x64 -host_arch=x64 >nul || exit /b 1
if not exist build\tests mkdir build\tests
cl /nologo /std:c++latest /EHsc /W4 /utf-8 /Icore /Itests /Fobuild\tests\ /Febuild\tests\ca_tests.exe core\*.cpp tests\*.cpp || exit /b 1
build\tests\ca_tests.exe %*
