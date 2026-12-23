# Builds the portable component with the host compiler. No ESP-IDF needed.
cmake_minimum_required(VERSION 3.16)
project({{project_slug}}_host_test C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
add_compile_options(-Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes)

set(COMPONENT ${CMAKE_CURRENT_SOURCE_DIR}/../components/app_logic)
add_executable(test_app_logic test_app_logic.c ${COMPONENT}/app_logic.c)
target_include_directories(test_app_logic PRIVATE ${COMPONENT}/include)

enable_testing()
add_test(NAME app_logic COMMAND test_app_logic)
