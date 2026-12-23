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
# Strict C11 hides POSIX declarations (getopt, nanosleep) unless they are requested.
target_compile_definitions(build_flags INTERFACE _POSIX_C_SOURCE=200809L)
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

# app_logic knows only the interface in board.h; it never touches a file or a register.
add_library(app_logic src/blink.c)
target_include_directories(app_logic PUBLIC include)
target_link_libraries(app_logic PRIVATE build_flags)

add_library(board_linux src/board_linux.c)
target_include_directories(board_linux PUBLIC include)
target_link_libraries(board_linux PRIVATE build_flags)

add_executable(app src/main.c)
set_target_properties(app PROPERTIES OUTPUT_NAME {{project_slug}})
target_link_libraries(app PRIVATE app_logic board_linux build_flags)

include(GNUInstallDirs)
configure_file(systemd/{{project_slug}}.service.in {{project_slug}}.service @ONLY)
install(TARGETS app RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/{{project_slug}}.service DESTINATION lib/systemd/system)

include(CTest)
if(BUILD_TESTING)
  add_executable(test_blink tests/test_blink.c tests/board_mock.c)
  add_executable(test_board_linux tests/test_board_linux.c)
  foreach(t test_blink test_board_linux)
    target_include_directories(${t} SYSTEM PRIVATE tests/vendor)
    target_link_libraries(${t} PRIVATE app_logic board_linux build_flags)
    add_test(NAME ${t} COMMAND ${t})
  endforeach()

  # Run the real program against a directory that imitates /sys/class/leds.
  set(fake_leds ${CMAKE_CURRENT_BINARY_DIR}/fake-leds-app)
  file(WRITE ${fake_leds}/demo/brightness "0\n")
  add_test(NAME app_blinks COMMAND app -d ${fake_leds} -l demo -n 2 -p 1)
  set_tests_properties(app_blinks PROPERTIES PASS_REGULAR_EXPRESSION "blinked 2 times")

  find_program(BASH_PROGRAM bash)
  if(BASH_PROGRAM)
    add_test(NAME deploy_dry_run COMMAND ${CMAKE_COMMAND} -E env
      DRY_RUN=1 TARGET_HOST=board.example.com TARGET_USER=user
      BINARY=$<TARGET_FILE:app> UNIT=${CMAKE_CURRENT_BINARY_DIR}/{{project_slug}}.service
      ${BASH_PROGRAM} ${CMAKE_CURRENT_SOURCE_DIR}/scripts/deploy.sh)
  endif()
endif()

include(cmake/dev-tools.cmake)
