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

# Sysroot for host build (headers/libs in build environment)
set(CMAKE_SYSROOT "/usr/aarch64-linux-gnu")
set(CMAKE_FIND_ROOT_PATH "${CMAKE_SYSROOT}")

# Search for programs in build host, libraries in target
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

# Static linking preferred for SDL2 dependencies
set(ANDROID_STL_FORCE_PACKAGES ON)
set(BUILD_SHARED_LIBS OFF)