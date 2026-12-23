cmake_minimum_required(VERSION 3.16)
project(eos_mempool C)
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/EngosCommon.cmake)
eos_require(common)

add_library(eos_mempool STATIC src/mempool.c)
target_include_directories(eos_mempool PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(eos_mempool PUBLIC eos_common)
eos_configure(eos_mempool)

# Default configuration: double-free check on, poison off.
eos_add_test(test_mempool SOURCES tests/test_mempool.c LIBS eos_mempool)

# The same test source against the other compile-time configurations. Each variant compiles
# src/mempool.c itself, with the same definitions as the test, instead of linking eos_mempool:
# the options must be identical for the library and its users.
function(eos_mempool_add_variant name)
  if(NOT EOS_BUILD_TESTS)
    return()
  endif()
  eos_add_test(${name} SOURCES tests/test_mempool.c src/mempool.c LIBS eos_common)
  target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_compile_definitions(${name} PRIVATE ${ARGN})
endfunction()

eos_mempool_add_variant(test_mempool_poison         EOS_MEMPOOL_POISON=1)
eos_mempool_add_variant(test_mempool_nocheck        EOS_MEMPOOL_DOUBLE_FREE_CHECK=0)
eos_mempool_add_variant(test_mempool_nocheck_poison EOS_MEMPOOL_DOUBLE_FREE_CHECK=0 EOS_MEMPOOL_POISON=1)

# The lock callbacks are exercised with real threads where POSIX threads exist (the library
# itself does not need them). Run under ThreadSanitizer with: make TSAN=1 test
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads)
if(CMAKE_USE_PTHREADS_INIT)
  eos_add_test(test_mempool_threads SOURCES tests/test_mempool_threads.c
               LIBS eos_mempool Threads::Threads)
endif()

eos_add_example(mempool_demo SOURCES examples/mempool_demo.c LIBS eos_mempool)
