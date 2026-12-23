cmake_minimum_required(VERSION 3.16)
project(eos_hal C)
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/EngosCommon.cmake)
eos_require(common)

# eos_hal: the interfaces only (header-only, usable in firmware).
add_library(eos_hal INTERFACE)
target_include_directories(eos_hal INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(eos_hal INTERFACE eos_common)

# eos_hal_mock: host-side fakes for unit tests.
add_library(eos_hal_mock STATIC
  src/mock_gpio.c src/mock_uart.c src/mock_spi.c src/mock_i2c.c
  src/mock_can.c src/mock_adc.c src/mock_pwm.c src/mock_clock.c)
target_link_libraries(eos_hal_mock PUBLIC eos_hal)
eos_configure(eos_hal_mock)

# The example driver for a made-up sensor, built as a library so tests and demo share it.
if(EOS_BUILD_TESTS OR EOS_BUILD_EXAMPLES)
  add_library(eos_hal_example_edu_t1 STATIC examples/edu_t1.c)
  target_include_directories(eos_hal_example_edu_t1 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/examples)
  target_link_libraries(eos_hal_example_edu_t1 PUBLIC eos_hal)
  eos_configure(eos_hal_example_edu_t1)
endif()

eos_add_test(test_hal_io SOURCES tests/test_hal_io.c LIBS eos_hal_mock)
eos_add_test(test_hal_bus SOURCES tests/test_hal_bus.c LIBS eos_hal_mock)
eos_add_test(test_edu_t1 SOURCES tests/test_edu_t1.c LIBS eos_hal_mock eos_hal_example_edu_t1)
eos_add_example(edu_t1_demo SOURCES examples/edu_t1_demo.c
  LIBS eos_hal_mock eos_hal_example_edu_t1)
