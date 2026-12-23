# Shared CMake helpers for every Engineering OS C/C++ library ("eos" libraries).
#
# In c/<lib>/CMakeLists.txt:
#
#   cmake_minimum_required(VERSION 3.16)
#   project(eos_ringbuf C)
#   include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/EngosCommon.cmake)
#   eos_require(common)                               # sibling libraries this one depends on
#   add_library(eos_ringbuf STATIC src/ringbuf.c)
#   target_include_directories(eos_ringbuf PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
#   target_link_libraries(eos_ringbuf PUBLIC eos_common)
#   eos_configure(eos_ringbuf)
#   eos_add_test(test_ringbuf SOURCES tests/test_ringbuf.c LIBS eos_ringbuf)
#   eos_add_example(ringbuf_demo SOURCES examples/ringbuf_demo.c LIBS eos_ringbuf)
#
# Options (set with -D on the cmake command line):
#   EOS_BUILD_TESTS     ON   build unit tests and register them with CTest
#   EOS_BUILD_EXAMPLES  ON   build example programs
#   EOS_SANITIZERS      OFF  build with AddressSanitizer + UndefinedBehaviorSanitizer
#   EOS_TSAN            OFF  build with ThreadSanitizer instead (mutually exclusive with EOS_SANITIZERS)
#   EOS_WERROR          ON   treat warnings as errors
include_guard(GLOBAL)

option(EOS_BUILD_TESTS    "Build unit tests"            ON)
option(EOS_BUILD_EXAMPLES "Build examples"              ON)
option(EOS_SANITIZERS     "Build with ASan + UBSan"     OFF)
option(EOS_TSAN           "Build with ThreadSanitizer"  OFF)
option(EOS_WERROR         "Treat warnings as errors"    ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Root of reusable-libraries/, wherever the including CMakeLists.txt lives.
get_filename_component(EOS_LIB_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(EOS_LIB_ROOT "${EOS_LIB_ROOT}" CACHE INTERNAL "reusable-libraries root")
set(EOS_UTEST_INCLUDE_DIR "${EOS_LIB_ROOT}/c/test-framework" CACHE INTERNAL "utest.h location")

if(EOS_SANITIZERS AND EOS_TSAN)
  message(FATAL_ERROR "EOS_SANITIZERS and EOS_TSAN cannot both be ON")
endif()

# eos_configure(<target>) - language standard, warnings and sanitizers for one target.
function(eos_configure target)
  get_target_property(_type ${target} TYPE)
  if(_type STREQUAL "INTERFACE_LIBRARY")
    return()                      # header-only: consumers bring their own flags
  endif()
  set_target_properties(${target} PROPERTIES
    C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF
    CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
  target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion
    $<$<COMPILE_LANGUAGE:C>:-Wstrict-prototypes>)
  if(EOS_WERROR)
    target_compile_options(${target} PRIVATE -Werror)
  endif()
  if(EOS_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer
      -fno-sanitize-recover=undefined)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
  elseif(EOS_TSAN)
    target_compile_options(${target} PRIVATE -fsanitize=thread -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=thread)
  endif()
endfunction()

# eos_require(<lib> [<lib> ...]) - make sibling libraries available as targets eos_<lib>, whether
# this library is configured on its own or as part of the whole tree. Dependencies pulled in this
# way are built without their own tests and examples.
function(eos_require)
  foreach(lib IN LISTS ARGN)
    string(REPLACE "-" "_" _tgt "eos_${lib}")
    if(NOT TARGET ${_tgt})
      set(EOS_BUILD_TESTS OFF)
      set(EOS_BUILD_EXAMPLES OFF)
      if(EXISTS "${EOS_LIB_ROOT}/c/${lib}/CMakeLists.txt")
        add_subdirectory("${EOS_LIB_ROOT}/c/${lib}" "${CMAKE_BINARY_DIR}/_eos_deps/c_${lib}")
      elseif(EXISTS "${EOS_LIB_ROOT}/cpp/${lib}/CMakeLists.txt")
        add_subdirectory("${EOS_LIB_ROOT}/cpp/${lib}" "${CMAKE_BINARY_DIR}/_eos_deps/cpp_${lib}")
      else()
        message(FATAL_ERROR "eos_require: no library named '${lib}' under ${EOS_LIB_ROOT}/c or /cpp")
      endif()
    endif()
  endforeach()
endfunction()

# eos_add_test(<name> SOURCES a.c [b.c ...] [LIBS lib1 lib2 ...])
function(eos_add_test name)
  if(NOT EOS_BUILD_TESTS)
    return()
  endif()
  cmake_parse_arguments(ARG "" "" "SOURCES;LIBS" ${ARGN})
  add_executable(${name} ${ARG_SOURCES})
  target_include_directories(${name} PRIVATE ${EOS_UTEST_INCLUDE_DIR})
  if(ARG_LIBS)
    target_link_libraries(${name} PRIVATE ${ARG_LIBS})
  endif()
  eos_configure(${name})
  add_test(NAME ${name} COMMAND ${name})
endfunction()

# eos_add_example(<name> SOURCES a.c [LIBS ...])
function(eos_add_example name)
  if(NOT EOS_BUILD_EXAMPLES)
    return()
  endif()
  cmake_parse_arguments(ARG "" "" "SOURCES;LIBS" ${ARGN})
  add_executable(${name} ${ARG_SOURCES})
  if(ARG_LIBS)
    target_link_libraries(${name} PRIVATE ${ARG_LIBS})
  endif()
  eos_configure(${name})
endfunction()

if(EOS_BUILD_TESTS)
  enable_testing()
endif()
