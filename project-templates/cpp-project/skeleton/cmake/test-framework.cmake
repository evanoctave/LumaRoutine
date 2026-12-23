# Defines the interface target `test_framework`. The default needs nothing; the other two are
# downloaded at configure time (needs git and a network the first time).
set(TEST_FRAMEWORK "minitest" CACHE STRING "Test framework: minitest, catch2 or googletest")
set_property(CACHE TEST_FRAMEWORK PROPERTY STRINGS minitest catch2 googletest)

add_library(test_framework INTERFACE)

if(TEST_FRAMEWORK STREQUAL "minitest")
  target_sources(test_framework INTERFACE ${PROJECT_SOURCE_DIR}/tests/test_main.cpp)
elseif(TEST_FRAMEWORK STREQUAL "catch2")
  include(FetchContent)
  # SYSTEM (CMake 3.25+) keeps warnings in their headers from failing the -Werror build.
  FetchContent_Declare(Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.5.2
    GIT_SHALLOW TRUE
    SYSTEM)
  FetchContent_MakeAvailable(Catch2)
  target_link_libraries(test_framework INTERFACE Catch2::Catch2WithMain)
  target_compile_definitions(test_framework INTERFACE TESTING_USE_CATCH2)
elseif(TEST_FRAMEWORK STREQUAL "googletest")
  include(FetchContent)
  set(INSTALL_GTEST OFF)
  set(BUILD_GMOCK OFF)
  FetchContent_Declare(googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.14.0
    GIT_SHALLOW TRUE
    SYSTEM)
  FetchContent_MakeAvailable(googletest)
  target_link_libraries(test_framework INTERFACE GTest::gtest_main)
  target_compile_definitions(test_framework INTERFACE TESTING_USE_GOOGLETEST)
else()
  message(FATAL_ERROR "TEST_FRAMEWORK must be minitest, catch2 or googletest")
endif()
