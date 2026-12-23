cmake_minimum_required(VERSION 3.16)
project(eos_fsm C)
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/EngosCommon.cmake)
eos_require(common)

add_library(eos_fsm STATIC src/fsm.c)
target_include_directories(eos_fsm PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(eos_fsm PUBLIC eos_common)
eos_configure(eos_fsm)

# The engine tests, then the example machine's own tests: examples/button.c is compiled into
# both the demo program and test_fsm_button, so the example in the README is a tested one.
eos_add_test(test_fsm SOURCES tests/test_fsm.c LIBS eos_fsm)
eos_add_test(test_fsm_button SOURCES tests/test_button.c examples/button.c LIBS eos_fsm)
eos_add_example(fsm_button_demo SOURCES examples/button_demo.c examples/button.c LIBS eos_fsm)
