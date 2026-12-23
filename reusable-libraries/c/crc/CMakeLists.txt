cmake_minimum_required(VERSION 3.16)
project(eos_crc C)
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/EngosCommon.cmake)
eos_require(common)

add_library(eos_crc STATIC src/crc.c src/crc_presets.c src/checksum.c)
target_include_directories(eos_crc PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(eos_crc PUBLIC eos_common)
eos_configure(eos_crc)

eos_add_test(test_crc SOURCES tests/test_crc.c LIBS eos_crc)
eos_add_example(crc_frame_demo SOURCES examples/crc_frame_demo.c LIBS eos_crc)
eos_add_example(crc_bench SOURCES examples/crc_bench.c LIBS eos_crc)
