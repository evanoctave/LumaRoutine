# Builds the portable component, its tests and the simulator with the host compiler.
cmake_minimum_required(VERSION 3.16)
project({{project_slug}}_host_test C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
add_compile_options(-Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes)

set(COMPONENT ${CMAKE_CURRENT_SOURCE_DIR}/../components/device_logic)
add_library(device_logic STATIC ${COMPONENT}/device_logic.c)
target_include_directories(device_logic PUBLIC ${COMPONENT}/include)

add_executable(test_device_logic test_device_logic.c)
target_link_libraries(test_device_logic PRIVATE device_logic)

add_executable(device_sim ../host_sim/sim_main.c)
target_link_libraries(device_sim PRIVATE device_logic)

enable_testing()
add_test(NAME device_logic COMMAND test_device_logic)
# Exit code 77 means "mosquitto is not installed" and is reported as skipped.
add_test(NAME mqtt_integration
         COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/../host_sim/integration_test.sh
                 $<TARGET_FILE:device_sim>)
set_tests_properties(mqtt_integration PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)
