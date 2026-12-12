@echo off
echo Configuring project
cmake -B build -G "MinGW Makefiles"

echo.
echo Building project
cmake --build build

echo.
echo Built targets:
echo   build\server.exe
echo   build\client.exe
echo.
pause