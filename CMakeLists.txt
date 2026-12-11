cmake_minimum_required(VERSION 3.20)
project(chess_studio LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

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
if(WIN32)
    target_link_libraries(chess_studio PRIVATE ws2_32 ole32 uuid advapi32)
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
