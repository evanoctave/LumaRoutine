cmake_minimum_required(VERSION 3.16)
project(eos_timing C)
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/EngosCommon.cmake)
eos_require(common)

# Core: freestanding C11, no operating system needed. One source file per feature so that a
# static link pulls in only the features a program uses.
add_library(eos_timing STATIC
  src/timing.c
  src/timing_timer.c
  src/timing_stopwatch.c
  src/timing_bucket.c)
target_include_directories(eos_timing PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(eos_timing PUBLIC eos_common)
eos_configure(eos_timing)

eos_add_test(test_timing SOURCES tests/test_timing.c LIBS eos_timing)

# Host clock port: needs POSIX clock_gettime/nanosleep (Linux, macOS). "Generic" is the CMake
# system name of a bare-metal cross build, where this target must not exist.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Generic" AND NOT WIN32)
  add_library(eos_timing_host STATIC src/timing_host.c)
  target_link_libraries(eos_timing_host PUBLIC eos_timing)
  eos_configure(eos_timing_host)

  eos_add_test(test_timing_host SOURCES tests/test_timing_host.c LIBS eos_timing_host)
  eos_add_example(timing_demo SOURCES examples/timing_demo.c LIBS eos_timing_host)
endif()
