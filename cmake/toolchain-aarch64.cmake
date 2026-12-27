# CMake toolchain file for cross-compiling to aarch64-linux-gnu
# Matches LG webOS TV's glibc 2.35 ABI (NOT the armv7 kit!)

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

# Prefer aarch64-linux-gnu-gcc if available, else fallback
find_program(AARCH64_GCC NAMES aarch64-linux-gnu-gcc gcc-10-aarch64-linux-gnu)
find_program(AARCH64_CXX NAMES aarch64-linux-gnu-g++ g++-10-aarch64-linux-gnu)
find_program(AARCH64_OBJCOPY NAMES aarch64-linux-gnu-objcopy objcopy-aarch64-linux-gnu)

set(CMAKE_C_COMPILER ${AARCH64_GCC})
set(CMAKE_CXX_COMPILER ${AARCH64_CXX})
set(CMAKE_OBJCOPY ${AARCH64_OBJCOPY})

# No CMAKE_SYSROOT: Debian's cross-gcc already knows its multiarch paths
# (/usr/aarch64-linux-gnu/lib/aarch64-linux-gnu); forcing a sysroot hides them.

# Multiarch layout: arm64 dev packages land in /usr/lib/aarch64-linux-gnu
# and /usr/include. Setting the library architecture makes find_library and
# find_package target the arm64 triplet and skip host x86_64 packages.
set(CMAKE_LIBRARY_ARCHITECTURE aarch64-linux-gnu)
set(CMAKE_FIND_ROOT_PATH "/")

# Search for programs in build host, libraries/packages in target
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Static linking preferred for SDL2 dependencies
set(BUILD_SHARED_LIBS OFF)