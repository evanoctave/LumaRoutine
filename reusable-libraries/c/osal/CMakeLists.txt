cmake_minimum_required(VERSION 3.16)
project(eos_osal C)
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/EngosCommon.cmake)
eos_require(common)

# ---- no-OS port: freestanding C, builds anywhere (also on the host, where the tests drive it
# ---- with simulated interrupt and tick hooks). Link it INSTEAD of eos_osal, never with it.
add_library(eos_osal_noos STATIC src/osal_noos.c)
target_include_directories(eos_osal_noos PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_definitions(eos_osal_noos PUBLIC EOS_OSAL_PORT_NOOS=1)
target_link_libraries(eos_osal_noos PUBLIC eos_common)
eos_configure(eos_osal_noos)

eos_add_test(test_osal_noos SOURCES tests/test_osal_noos.c LIBS eos_osal_noos)
if(EOS_BUILD_TESTS)
  # A wait that never ends must show up as a failed test, not as a build that never finishes.
  set_tests_properties(test_osal_noos PROPERTIES TIMEOUT 300)
endif()
eos_add_example(osal_noos_superloop SOURCES examples/osal_noos_superloop.c LIBS eos_osal_noos)

# ---- POSIX port: the default target `eos_osal`. Needs pthreads, so it is guarded.
if(NOT UNIX)
  message(STATUS "eos_osal: the POSIX port needs a Unix-like host; only eos_osal_noos is built")
  return()
endif()

set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

# eos_osal_define_posix(<target> [<extra compile definition> ...])
function(eos_osal_define_posix target)
  add_library(${target} STATIC src/osal_posix.c)
  target_include_directories(${target} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_compile_definitions(${target} PUBLIC EOS_OSAL_PORT_POSIX=1 PRIVATE ${ARGN})
  target_link_libraries(${target} PUBLIC eos_common Threads::Threads)
  eos_configure(${target})
endfunction()

eos_osal_define_posix(eos_osal)

eos_add_test(test_osal SOURCES tests/test_osal.c LIBS eos_osal)
eos_add_example(osal_demo SOURCES examples/osal_demo.c LIBS eos_osal)

if(EOS_BUILD_TESTS)
  # The same tests against the timed-wait fallback used where pthread_condattr_setclock() does
  # not exist (macOS). Forcing it here means that code path is exercised on every host.
  eos_osal_define_posix(eos_osal_realtime_cond EOS_OSAL_POSIX_FORCE_REALTIME_COND=1)
  eos_add_test(test_osal_realtime_cond SOURCES tests/test_osal.c LIBS eos_osal_realtime_cond)
  set_tests_properties(test_osal test_osal_realtime_cond PROPERTIES TIMEOUT 300)
endif()
