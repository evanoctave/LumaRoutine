cmake_minimum_required(VERSION 3.16)
project(eos_cqueue C)
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/EngosCommon.cmake)
eos_require(common)

add_library(eos_cqueue STATIC src/cqueue.c)
target_include_directories(eos_cqueue PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(eos_cqueue PUBLIC eos_common)
eos_configure(eos_cqueue)

eos_add_test(test_cqueue SOURCES tests/test_cqueue.c LIBS eos_cqueue)
eos_add_example(cqueue_event_queue SOURCES examples/event_queue.c LIBS eos_cqueue)
