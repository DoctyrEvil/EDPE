@echo off
rem Build hookbench (NMake, Release) inside the hb worktree. Run from any shell.
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cmake -S "%~dp0.." -B "%~dp0..\build-nmake" -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release || exit /b 1
cmake --build "%~dp0..\build-nmake" --target hookbench || exit /b 1
