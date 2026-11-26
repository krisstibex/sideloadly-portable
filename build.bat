@echo off
setlocal
cd /d "%~dp0"

windres Launcher.rc -O coff -o Launcher-res.o

g++ -std=c++17 -O2 -municode -mwindows -static -static-libgcc -static-libstdc++ .\src\Launcher.cpp .\Launcher-res.o -o sideportable.exe

rm Launcher-res.o

echo done.

pause
