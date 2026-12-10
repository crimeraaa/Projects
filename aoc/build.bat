@rem Turns off the printing of each line, for cleanliness.
@echo OFF

rem Strip the surrounding quotes (~), get the *d*rive and *p*ath
rem of the current script (%0).
pushd %~dp0

set DAY=day2

rem Toggle AddressSanitizer. Use one line and comment out the other as needed.
set ASAN_FLAGS=/fsanitize=address
rem set ASAN_FLAGS=

rem When linking, enable debug information.
rem Note that /debug causes %DAY%.pdb to be created in the same directory.
set LINK_FLAGS=/link /debug
set CL_FLAGS=/nologo /EHsc /W3 /Zi %ASAN_FLAGS% /std:c++17 /Fo"obj\\" /Fe"bin\\"

rem Make the output directories if and only if they aren't present yet.
if not exist obj\ mkdir obj
if not exist bin\ mkdir bin

echo Compilation command: clang-cl.exe %CL_FLAGS% %DAY%.cpp %LINK_FLAGS%
cl.exe %CL_FLAGS% %DAY%.cpp %LINK_FLAGS%

rem Don't run the executable if an error occurred during compilation.
if %ERRORLEVEL% NEQ 0 ( exit /B 1 )

rem Assuming compilation was successful, run the executable and its arguments.
echo Execution command: %~dp0.\bin\%DAY%.exe %*
%~dp0.\bin\%DAY%.exe %*

rem Variable cleanup.
set "CL_FLAGS="
set "LINK_FLAGS="
set "ASAN_FLAGS="
set "DAY="

popd
