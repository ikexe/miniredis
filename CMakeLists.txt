
cmake_minimum_required(VERSION 3.16)

project(MiniRedis LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(miniredis
    src/main.cpp
    src/store.cpp
    src/command.cpp
    src/server.cpp
    src/resp.cpp
)

target_include_directories(miniredis PRIVATE include)

target_compile_options(miniredis PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)
