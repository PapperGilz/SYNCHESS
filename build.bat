@echo off
echo Building SYNCHESS...
windres assets\synchess.rc -O coff -o synchess_res.o
gcc src\sync_chess.c synchess_res.o -o SYNCHESS.exe -mwindows -lws2_32 -lwinmm -O2 -s
if %errorlevel% neq 0 (
    echo Build failed!
    pause
    exit /b 1
)
del synchess_res.o
echo Build complete: SYNCHESS.exe
