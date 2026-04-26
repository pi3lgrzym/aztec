cmake_minimum_required(VERSION 3.16)
project(AztecDR LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Wymaga Qt6. Jezeli masz Qt5, zmien na find_package(Qt5 ...).
find_package(Qt6 REQUIRED COMPONENTS Widgets)

set(SOURCES
    src/main.cpp
    src/MainWindow.cpp
    src/MainWindow.h
    src/AztecDecoder.cpp
    src/AztecDecoder.h
)

add_executable(AztecDR WIN32 ${SOURCES})

target_link_libraries(AztecDR PRIVATE Qt6::Widgets)

# UTF-8 zrodla pod MSVC
if(MSVC)
    target_compile_options(AztecDR PRIVATE /utf-8 /W3)
else()
    target_compile_options(AztecDR PRIVATE -Wall -Wextra)
endif()

# Na Windows: deploy Qt DLL przy `make install` lub `cmake --install`.
install(TARGETS AztecDR RUNTIME DESTINATION bin)

# CLI test (opcjonalnie - osobny target bez Qt)
add_executable(aztec_cli
    cli_test/main.cpp
    src/AztecDecoder.cpp
    src/AztecDecoder.h
)
target_include_directories(aztec_cli PRIVATE src)
set_target_properties(aztec_cli PROPERTIES
    AUTOMOC OFF AUTORCC OFF AUTOUIC OFF)
