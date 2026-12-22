cmake_minimum_required(VERSION 3.16)
project(dz_po_plusam LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_executable(dz_po_plusam main.cpp Arithmetic.cpp Haffman.cpp Deflate.cpp RLE.cpp)

target_compile_features(dz_po_plusam PRIVATE cxx_std_17)

if(MSVC)
    target_compile_options(dz_po_plusam PRIVATE /W4 /EHsc /O2)
else()
    target_compile_options(dz_po_plusam PRIVATE -Wall -Wextra -Wpedantic -O2)
endif()
