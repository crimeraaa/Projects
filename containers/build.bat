@echo off

pushd %~dp0

if not exist bin\ ( mkdir bin )
if not exist obj\ ( mkdir obj )

set CL_FLAGS=/nologo /EHsc /W4 /Zi /std:c++17 /fsanitize=address /Fo"obj\\" /Fe"bin\\"
set COMPILE=cl.exe %CL_FLAGS% main.cpp 

echo Compile command: %COMPILE%
%COMPILE%

set "CL_FLAGS="
set "COMPILE="

if %ERRORLEVEL% neq 0 ( exit /B 1 )

.\bin\main.exe %*

popd
