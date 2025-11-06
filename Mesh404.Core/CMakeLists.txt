cmake_minimum_required(VERSION 3.22)
project(Mesh404.Core LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)

add_library(Mesh404.Core SHARED
    src/mesh404.cpp
    src/renderer.cpp
    src/scenes.cpp
    src/filesandbox.cpp
)

target_include_directories(Mesh404.Core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

target_link_libraries(Mesh404.Core
    d3d11
    dxgi
    d3dcompiler
)

# Ensure UNICODE
add_definitions(-DUNICODE -D_UNICODE)
