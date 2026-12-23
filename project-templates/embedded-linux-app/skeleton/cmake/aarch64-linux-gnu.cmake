# Cross-compile for 64-bit ARM Linux and run the tests under QEMU user-mode emulation.
# Debian/Ubuntu packages: gcc-aarch64-linux-gnu libc6-dev-arm64-cross qemu-user
#
# To build for a particular image, export before the FIRST configure (delete
# build/cross-aarch64 when you change them):
#   CROSS_PREFIX    compiler prefix of that image's SDK, e.g. /opt/sdk/bin/aarch64-linux-
#   TARGET_SYSROOT  that SDK's sysroot
# Do not rely on TARGET_SYSROOT with the distribution compiler: it keeps finding its own C
# library. See docs/target-integration.md.
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

set(cross_prefix aarch64-linux-gnu-)
if(NOT "$ENV{CROSS_PREFIX}" STREQUAL "")
  set(cross_prefix $ENV{CROSS_PREFIX})
endif()
set(CMAKE_C_COMPILER ${cross_prefix}gcc)

set(runtime_root /usr/aarch64-linux-gnu)
if(NOT "$ENV{TARGET_SYSROOT}" STREQUAL "")
  if(NOT IS_DIRECTORY "$ENV{TARGET_SYSROOT}")
    message(FATAL_ERROR "TARGET_SYSROOT is not a directory: $ENV{TARGET_SYSROOT}")
  endif()
  set(CMAKE_SYSROOT $ENV{TARGET_SYSROOT})
  set(runtime_root $ENV{TARGET_SYSROOT})
endif()

# -L tells QEMU where the target's dynamic loader and C library are.
set(CMAKE_CROSSCOMPILING_EMULATOR qemu-aarch64 -L ${runtime_root})

set(CMAKE_FIND_ROOT_PATH ${runtime_root})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
