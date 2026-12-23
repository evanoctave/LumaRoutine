cmake_minimum_required(VERSION 3.16)
project(eos_error C)
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/EngosCommon.cmake)
eos_require(common)

add_library(eos_error STATIC src/error.c src/error_assert.c)
target_include_directories(eos_error PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(eos_error PUBLIC eos_common)
eos_configure(eos_error)

# Main test: replaces the assertion handler (link-time override) so that failures can be observed.
eos_add_test(test_error SOURCES tests/test_error.c LIBS eos_error)

# The same test source with the header's compile-time options switched.
function(eos_error_add_variant name)
  if(NOT EOS_BUILD_TESTS)
    return()
  endif()
  eos_add_test(${name} SOURCES tests/test_error.c LIBS eos_error)
  target_compile_definitions(${name} PRIVATE ${ARGN})
endfunction()

eos_error_add_variant(test_error_assert_off EOS_ERROR_ASSERT_ENABLE=0)
eos_error_add_variant(test_error_no_text    EOS_ERROR_ASSERT_TEXT=0)

# The default (hosted) handler: must print the message and call abort(). The program turns the
# abort into a normal exit after printing a marker; CTest then requires the message followed by
# the marker in the output.
eos_add_test(test_error_default_handler SOURCES tests/test_error_default_handler.c LIBS eos_error)
if(TARGET test_error_default_handler)
  set_tests_properties(test_error_default_handler PROPERTIES
    PASS_REGULAR_EXPRESSION
    "test_error_default_handler\\.c:[0-9]+: assertion failed: value == 42.*abort\\(\\) was called")
endif()

eos_add_example(error_demo SOURCES examples/error_demo.c LIBS eos_error)
