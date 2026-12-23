# Builds and tests every library in this directory in one go:
#
#   cmake -S reusable-libraries -B build/libs && cmake --build build/libs --parallel
#   ctest --test-dir build/libs --output-on-failure
#
# Each library also builds on its own (cd c/<lib> && make test).
cmake_minimum_required(VERSION 3.16)
project(eos_libraries C CXX)
include(${CMAKE_CURRENT_LIST_DIR}/cmake/EngosCommon.cmake)

file(GLOB _eos_lib_files RELATIVE ${CMAKE_CURRENT_LIST_DIR}
     ${CMAKE_CURRENT_LIST_DIR}/c/*/CMakeLists.txt
     ${CMAKE_CURRENT_LIST_DIR}/cpp/*/CMakeLists.txt)
list(SORT _eos_lib_files)
foreach(_f IN LISTS _eos_lib_files)
  get_filename_component(_dir ${_f} DIRECTORY)        # e.g. c/ringbuf
  get_filename_component(_name ${_dir} NAME)
  string(REPLACE "-" "_" _tgt "eos_${_name}")
  if(NOT TARGET ${_tgt})                               # may already exist via eos_require()
    add_subdirectory(${_dir})
  endif()
endforeach()
