@echo OFF

rem Strip the surrounding quotes (~), get the *d*rive and *path*
rem of the current script (%0).
pushd %~dp0


set CL_FLAGS=/nologo /EHsc /W3 /Zi /fsanitize=address /std:c++17 /Fo"obj\\" /Fe"bin\\"
set COMPILE=cl.exe %CL_FLAGS% poople.cpp /link /debug

if not exist obj\ ( mkdir obj )
if not exist bin\ ( mkdir bin )

echo Compile command: %COMPILE%
%COMPILE%

set "CL_FLAGS="
set "COMPILE="

rem Don't execute if an error occurred during compilation.
if %ERRORLEVEL% NEQ 0 ( exit /B 1 )

rem Compilation was successful so we can run the executable with its arguments.
set EXECUTE=.\bin\poople.exe %*

echo Execution command: %EXECUTE%
%EXECUTE%

set "EXECUTE="

popd
