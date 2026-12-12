cmake_minimum_required(VERSION 3.20)
project(chess_studio LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(WIN32)
    add_executable(chess_studio WIN32
        src/chess.cpp
        src/openings.cpp
        src/uci.cpp
        src/analysis.cpp
        src/commentary.cpp
        src/downloader.cpp
        src/server.cpp
        src/webview_host.cpp
        src/main.cpp
        src/app.rc
    )
    target_include_directories(chess_studio PRIVATE src)
    target_link_libraries(chess_studio PRIVATE ws2_32 ole32 uuid advapi32)
else()
    # Headless server for Linux/macOS (same core as Windows and Android).
    # The Android app is built separately from android/ (see android/README.md).
    find_package(ZLIB REQUIRED)
    find_package(Threads REQUIRED)
    add_executable(chess_studio_headless
        src/chess.cpp
        src/openings.cpp
        src/uci.cpp
        src/analysis.cpp
        src/commentary.cpp
        src/downloader.cpp
        src/archive.cpp
        src/server.cpp
        src/main_posix.cpp
    )
    target_include_directories(chess_studio_headless PRIVATE src)
    target_link_libraries(chess_studio_headless PRIVATE ZLIB::ZLIB Threads::Threads)
endif()

enable_testing()
add_executable(test_chess
    src/chess.cpp
    src/openings.cpp
    src/analysis.cpp
    src/commentary.cpp
    tests/test_chess.cpp
)
target_include_directories(test_chess PRIVATE src)
add_test(NAME core_tests COMMAND test_chess)
