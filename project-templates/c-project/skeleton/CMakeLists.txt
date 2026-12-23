cmake_minimum_required(VERSION 3.21)
project({{project_slug}} VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(WERROR "Treat compiler warnings as errors" ON)
option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

# Flags live on an interface target so that only this project's code receives them.
add_library(build_flags INTERFACE)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(build_flags INTERFACE
    -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wstrict-prototypes
    $<$<BOOL:${WERROR}>:-Werror>)
  if(SANITIZE)
    set(san_flags -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
    target_compile_options(build_flags INTERFACE ${san_flags})
    target_link_options(build_flags INTERFACE ${san_flags})
  endif()
endif()

# The logic is a library so that the program and the tests link the same object code.
add_library(project_core src/greeting.c)
target_include_directories(project_core PUBLIC include)
target_link_libraries(project_core PRIVATE build_flags)

add_executable(app src/main.c)
set_target_properties(app PROPERTIES OUTPUT_NAME {{project_slug}})
target_link_libraries(app PRIVATE project_core build_flags)

include(CTest)
if(BUILD_TESTING)
  add_executable(test_greeting tests/test_greeting.c)
  target_include_directories(test_greeting SYSTEM PRIVATE tests/vendor)
  target_link_libraries(test_greeting PRIVATE project_core build_flags)
  add_test(NAME greeting_unit COMMAND test_greeting)

  add_test(NAME app_runs COMMAND app)
  set_tests_properties(app_runs PROPERTIES PASS_REGULAR_EXPRESSION "Hello, world!")
endif()

include(cmake/dev-tools.cmake)
