cmake_minimum_required(VERSION 3.21)
project({{project_slug}} VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(WERROR "Treat compiler warnings as errors" ON)
option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

# Flags live on an interface target so that fetched third-party code does not receive them.
add_library(build_flags INTERFACE)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(build_flags INTERFACE
    -Wall -Wextra -Wpedantic -Wshadow -Wconversion
    $<$<BOOL:${WERROR}>:-Werror>)
  if(SANITIZE)
    set(san_flags -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
    target_compile_options(build_flags INTERFACE ${san_flags})
    target_link_options(build_flags INTERFACE ${san_flags})
  endif()
endif()

# The logic is a library so that the program and the tests link the same object code.
add_library(project_core src/greeting.cpp)
target_include_directories(project_core PUBLIC include)
target_link_libraries(project_core PRIVATE build_flags)

add_executable(app app/main.cpp)
set_target_properties(app PROPERTIES OUTPUT_NAME {{project_slug}})
target_link_libraries(app PRIVATE project_core build_flags)

include(CTest)
if(BUILD_TESTING)
  include(cmake/test-framework.cmake)
  add_executable(unit_tests tests/test_greeting.cpp)
  target_link_libraries(unit_tests PRIVATE project_core test_framework build_flags)
  add_test(NAME unit_tests COMMAND unit_tests)

  add_test(NAME app_runs COMMAND app)
  set_tests_properties(app_runs PROPERTIES PASS_REGULAR_EXPRESSION "Hello, world!")
endif()

include(cmake/dev-tools.cmake)
