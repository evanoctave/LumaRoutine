cmake_minimum_required(VERSION 3.16)
project(eos_common C)
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/EngosCommon.cmake)

add_library(eos_common STATIC src/status.c)
target_include_directories(eos_common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
eos_configure(eos_common)

eos_add_test(test_common SOURCES tests/test_common.c LIBS eos_common)
