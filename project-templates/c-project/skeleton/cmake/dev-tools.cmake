# Targets for formatting, static analysis and API documentation. A missing tool gives a
# target that fails with its name, which is clearer than "no rule to make target".
function(add_tool_target target tool)
  find_program(TOOL_${target} NAMES ${tool})
  if(TOOL_${target})
    add_custom_target(${target} COMMAND ${TOOL_${target}} ${ARGN}
      WORKING_DIRECTORY ${PROJECT_SOURCE_DIR} VERBATIM)
  else()
    add_custom_target(${target}
      COMMAND ${CMAKE_COMMAND} -E echo "${tool} was not found; install it and configure again"
      COMMAND ${CMAKE_COMMAND} -E false VERBATIM)
  endif()
endfunction()

# Globbed at configure time: run `make configure` after adding a file.
file(GLOB_RECURSE project_sources RELATIVE ${PROJECT_SOURCE_DIR}
  ${PROJECT_SOURCE_DIR}/src/*.c ${PROJECT_SOURCE_DIR}/tests/test_*.c)
file(GLOB_RECURSE project_headers RELATIVE ${PROJECT_SOURCE_DIR}
  ${PROJECT_SOURCE_DIR}/include/*.h)

add_tool_target(format clang-format -i ${project_sources} ${project_headers})
add_tool_target(format-check clang-format --dry-run --Werror ${project_sources} ${project_headers})
add_tool_target(tidy clang-tidy -p ${CMAKE_BINARY_DIR} --quiet --warnings-as-errors=*
  "--header-filter=.*/include/.*" ${project_sources})
add_tool_target(cppcheck cppcheck --std=c11 --enable=warning,style,performance,portability
  --error-exitcode=1 --inline-suppr --quiet --suppress=missingIncludeSystem
  -I include src)
add_tool_target(docs doxygen Doxyfile)
