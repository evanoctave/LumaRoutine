cmake_minimum_required(VERSION 3.16)
project(eos_log C)
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/EngosCommon.cmake)
eos_require(common)

add_library(eos_log STATIC src/log.c)
target_include_directories(eos_log PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(eos_log PUBLIC eos_common)
eos_configure(eos_log)

eos_add_test(test_log SOURCES tests/test_log.c tests/test_log_compiled_out.c LIBS eos_log)

# The example uses POSIX isatty(); the threaded test uses pthreads. Neither exists on a
# bare-metal ("Generic") build.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Generic" AND NOT WIN32)
  eos_add_example(log_demo SOURCES examples/log_demo.c LIBS eos_log)
  if(EOS_BUILD_TESTS)
    find_package(Threads REQUIRED)
    eos_add_test(test_log_threads SOURCES tests/test_log_threads.c LIBS eos_log Threads::Threads)
  endif()
endif()
