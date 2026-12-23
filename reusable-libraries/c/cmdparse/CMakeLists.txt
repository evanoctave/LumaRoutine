cmake_minimum_required(VERSION 3.16)
project(eos_cmdparse C)
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/EngosCommon.cmake)
eos_require(common)

add_library(eos_cmdparse STATIC src/cmdparse.c)
target_include_directories(eos_cmdparse PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(eos_cmdparse PUBLIC eos_common)
eos_configure(eos_cmdparse)

eos_add_test(test_cmdparse SOURCES tests/test_cmdparse.c LIBS eos_cmdparse)
eos_add_example(cmdparse_console_demo SOURCES examples/console_demo.c LIBS eos_cmdparse)
