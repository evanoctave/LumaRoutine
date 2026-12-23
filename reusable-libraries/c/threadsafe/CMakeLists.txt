cmake_minimum_required(VERSION 3.16)
project(eos_threadsafe C)
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/EngosCommon.cmake)

# Hosted library: the blocking queue and all the tests need threads, which come from the POSIX
# port of eos_osal. Where that port is not built (non-Unix hosts) there is nothing to build.
if(NOT UNIX)
  message(STATUS "eos_threadsafe: needs the POSIX port of eos_osal (threads); skipped")
  return()
endif()

eos_require(common osal)

add_library(eos_threadsafe STATIC
  src/threadsafe_queue.c
  src/threadsafe_spsc.c
  src/threadsafe_stats.c)
target_include_directories(eos_threadsafe PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(eos_threadsafe PUBLIC eos_common eos_osal)
eos_configure(eos_threadsafe)

eos_add_test(test_threadsafe_queue SOURCES tests/test_threadsafe_queue.c LIBS eos_threadsafe)
eos_add_test(test_threadsafe_spsc  SOURCES tests/test_threadsafe_spsc.c  LIBS eos_threadsafe)
eos_add_test(test_threadsafe_stats SOURCES tests/test_threadsafe_stats.c LIBS eos_threadsafe)
if(EOS_BUILD_TESTS)
  # A deadlock or a lost wake-up shows up as a thread that never returns. The timeout turns
  # that into a failed test instead of a build that never finishes.
  set_tests_properties(test_threadsafe_queue test_threadsafe_spsc test_threadsafe_stats
                       PROPERTIES TIMEOUT 300)
endif()

eos_add_example(threadsafe_pipeline SOURCES examples/threadsafe_pipeline.c LIBS eos_threadsafe)
