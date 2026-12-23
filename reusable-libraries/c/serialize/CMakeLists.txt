cmake_minimum_required(VERSION 3.16)
project(eos_serialize C)
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/EngosCommon.cmake)
eos_require(common)

add_library(eos_serialize STATIC src/serialize.c)
target_include_directories(eos_serialize PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(eos_serialize PUBLIC eos_common)
eos_configure(eos_serialize)

eos_add_test(test_serialize SOURCES tests/test_serialize.c LIBS eos_serialize)
eos_add_example(sensor_packet SOURCES examples/sensor_packet.c LIBS eos_serialize)
