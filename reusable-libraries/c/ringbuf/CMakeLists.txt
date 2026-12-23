cmake_minimum_required(VERSION 3.16)
project(eos_ringbuf C)
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/EngosCommon.cmake)
eos_require(common)

# The index type is part of the struct layout, so the choice is a PUBLIC definition: everything
# that links eos_ringbuf is compiled with the same value as the library itself.
option(EOS_RINGBUF_ATOMIC
       "eos_ringbuf: store the indices as C11 atomics (needed when producer and consumer are threads)"
       OFF)

add_library(eos_ringbuf STATIC src/ringbuf.c)
target_include_directories(eos_ringbuf PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(eos_ringbuf PUBLIC eos_common)
if(EOS_RINGBUF_ATOMIC)
  target_compile_definitions(eos_ringbuf PUBLIC EOS_RINGBUF_ATOMIC=1)
endif()
eos_configure(eos_ringbuf)

eos_add_test(test_ringbuf SOURCES tests/test_ringbuf.c LIBS eos_ringbuf)
eos_add_example(ringbuf_line_reader SOURCES examples/line_reader.c LIBS eos_ringbuf)
eos_add_example(ringbuf_zero_copy SOURCES examples/zero_copy.c LIBS eos_ringbuf)

if(EOS_BUILD_TESTS)
  # Run the same unit tests against the index type the library was NOT configured with, so that
  # one `make test` covers both builds. This test compiles its own private copy of the source
  # instead of linking eos_ringbuf, because the two layouts must never meet in one program.
  if(EOS_RINGBUF_ATOMIC)
    set(_other_name test_ringbuf_plain)
    set(_other_value 0)
  else()
    set(_other_name test_ringbuf_atomic)
    set(_other_value 1)
  endif()
  eos_add_test(${_other_name} SOURCES tests/test_ringbuf.c src/ringbuf.c LIBS eos_common)
  target_include_directories(${_other_name} PRIVATE include)
  target_compile_definitions(${_other_name} PRIVATE EOS_RINGBUF_ATOMIC=${_other_value})

  # Two-thread stress test: always the atomic build (the plain build is not meant for threads),
  # again with a private copy of the source. Needs POSIX threads; skipped where there are none.
  set(THREADS_PREFER_PTHREAD_FLAG ON)
  find_package(Threads)
  if(CMAKE_USE_PTHREADS_INIT)
    eos_add_test(test_ringbuf_spsc SOURCES tests/test_ringbuf_spsc.c src/ringbuf.c
                 LIBS eos_common Threads::Threads)
    target_include_directories(test_ringbuf_spsc PRIVATE include)
    target_compile_definitions(test_ringbuf_spsc PRIVATE EOS_RINGBUF_ATOMIC=1)
  else()
    message(STATUS "eos_ringbuf: no POSIX threads, test_ringbuf_spsc not built")
  endif()
endif()
