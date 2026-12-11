@echo off
setlocal
if not exist build mkdir build

echo [1/2] Building tests...
g++ -std=c++20 -O3 -Wall -Wextra -Isrc src/chess.cpp src/openings.cpp src/analysis.cpp src/commentary.cpp tests/test_chess.cpp -o build/test_chess.exe
if errorlevel 1 exit /b 1

echo [2/2] Building ChessStudio.exe...
windres src/app.rc -O coff -o build/app.res
if errorlevel 1 exit /b 1
g++ -std=c++20 -O3 -Wall -Wextra -mwindows -static -Isrc src/chess.cpp src/openings.cpp src/uci.cpp src/analysis.cpp src/commentary.cpp src/downloader.cpp src/server.cpp src/webview_host.cpp src/main.cpp build/app.res -lws2_32 -lole32 -luuid -ladvapi32 -o build/ChessStudio.exe
if errorlevel 1 exit /b 1
copy /Y build\ChessStudio.exe build\chess_studio.exe >nul

echo Build succeeded: build\ChessStudio.exe
