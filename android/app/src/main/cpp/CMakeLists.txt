cmake_minimum_required(VERSION 3.22.1)
project(chessstudio_android LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Repository root (android/app/src/main/cpp -> ../../../../..): the same C++
# sources as the Windows build in src/.
get_filename_component(CS_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../../.." ABSOLUTE)
set(CS_SRC "${CS_REPO_ROOT}/src")

add_library(chessstudio SHARED
    ${CS_SRC}/chess.cpp
    ${CS_SRC}/openings.cpp
    ${CS_SRC}/analysis.cpp
    ${CS_SRC}/commentary.cpp
    ${CS_SRC}/uci.cpp
    ${CS_SRC}/downloader.cpp
    ${CS_SRC}/archive.cpp
    ${CS_SRC}/server.cpp
    android_main.cpp
)

target_include_directories(chessstudio PRIVATE ${CS_SRC})
target_compile_options(chessstudio PRIVATE -fexceptions -frtti -Wall -Wextra)
target_link_libraries(chessstudio PRIVATE log z)
# 16 KB page-size compatibility (Android 15+ devices, Google Play requirement).
target_link_options(chessstudio PRIVATE "-Wl,-z,max-page-size=16384")
