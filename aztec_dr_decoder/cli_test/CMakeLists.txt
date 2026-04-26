cmake_minimum_required(VERSION 3.16)
project(aztec_cli CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(aztec_cli
    main.cpp
    ../src/AztecDecoder.cpp
)
target_include_directories(aztec_cli PRIVATE ../src)
