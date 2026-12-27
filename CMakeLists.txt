cmake_minimum_required(VERSION 3.20)
project(Vosk VERSION 1.0.0 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fexceptions")

# Find system dependencies
find_package(SDL2 REQUIRED)
find_package(SDL2_ttf REQUIRED)
find_package(Boost REQUIRED COMPONENTS system json)
find_package(ALSA REQUIRED)

# Cross-compile toolchain settings
set(CMAKE_C_COMPILER_TARGET aarch64-linux-gnu)
set(CMAKE_CXX_COMPILER_TARGET aarch64-linux-gnu)

# Vosk library - built from source via ExternalProject
include(ExternalProject)

set(VOSK_VERSION "5.3.2")
set(VOSK_URL "https://github.com/alphacep/vosk-api/archive/refs/tags/v${VOSK_VERSION}.tar.gz")
set(OPENBLAS_VERSION "0.3.28")
set(OPENBLAS_URL "https://github.com/OpenMathLib/OpenBLAS/releases/download/v${OPENBLAS_VERSION}/OpenBLAS-${OPENBLAS_VERSION}.tar.gz")
set(OPENFST_VERSION "1.1.0")
set(OPENFST_URL "https://github.com/OpenFST/openfst/archive/refs/tags/${OPENFST_VERSION}.tar.gz")

set(DEPS_PREFIX "${CMAKE_BINARY_DIR}/deps")
set(OPENBLAS_BUILD_DIR "${DEPS_PREFIX}/openblas-build")
set(OPENFST_BUILD_DIR "${DEPS_PREFIX}/openfst-build")
set(VOSK_BUILD_DIR "${DEPS_PREFIX}/vosk-build")
set(OPENBLAS_INSTALL_DIR "${OPENBLAS_BUILD_DIR}/install")
set(OPENFST_INSTALL_DIR "${OPENFST_BUILD_DIR}/install")
set(VOSK_INSTALL_DIR "${VOSK_BUILD_DIR}/install")

# Also set system include/library directories for cross-compilation
set(CMAKE_FIND_ROOT_PATH_INCLUDE_DIR ${CMAKE_SYSROOT}/usr/include)
set(CMAKE_FIND_ROOT_PATH_LIBRARY_DIR ${CMAKE_SYSROOT}/usr/lib)

# Build OpenBLAS for aarch64 (required for Vosk)
ExternalProject_Add(openblas_external
    URL ${OPENBLAS_URL}
    PREFIX ${OPENBLAS_BUILD_DIR}
    CONFIGURE_COMMAND ""
    BUILD_COMMAND make -j${CMAKE_BUILD_PARALLEL_LEVEL} NO_SHARED=1 TARGET=ARMV8 NO_AFFINITY=1
    INSTALL_COMMAND
        ${CMAKE_COMMAND} -E make_directory <INSTALL_DIR>/lib <INSTALL_DIR>/include
    COMMAND ${CMAKE_COMMAND} -E copy <SOURCE_DIR>/libopenblas.a <INSTALL_DIR>/lib/
    COMMAND /bin/sh -c "cp <SOURCE_DIR>/cblas.h <SOURCE_DIR>/openblas_config.h <INSTALL_DIR>/include/ 2>/dev/null || true"
    INSTALL_BYPRODUCTS <INSTALL_DIR>/lib/libopenblas.a
    BUILD_IN_SOURCE 1
)

# Build OpenFST for aarch64 (depends on OpenBLAS)
ExternalProject_Add(openfst_external
    URL ${OPENFST_URL}
    PREFIX ${OPENFST_BUILD_DIR}
    DEPENDS openblas_external
    CONFIGURE_COMMAND
        <SOURCE_DIR>/configure \
            --host=aarch64-linux-gnu \
            --prefix=<INSTALL_DIR> \
            --enable-static \
            --disable-shared \
            --enable-far \
            --enable-ngram \
            --disable-fst-iothreap \
            --disable-fst-lock \
            --with-pic
    BUILD_COMMAND make -j${CMAKE_BUILD_PARALLEL_LEVEL}
    INSTALL_COMMAND make install
    INSTALL_BYPRODUCTS <INSTALL_DIR>/lib/libfst.a
    BUILD_IN_SOURCE 1
)

# Build Vosk (depends on OpenFST and OpenBLAS)
ExternalProject_Add(vosk_external
    URL ${VOSK_URL}
    PREFIX ${VOSK_BUILD_DIR}
    DEPENDS openfst_external
    CMAKE_ARGS
        -DCMAKE_SYSTEM_NAME=Linux
        -DCMAKE_SYSTEM_PROCESSOR=aarch64
        -DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}
        -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
        -DCMAKE_CXX_COMPILER_TARGET=aarch64-linux-gnu
        -DCMAKE_SYSROOT=${CMAKE_SYSROOT}
        -DCMAKE_PREFIX_PATH=${OPENFST_INSTALL_DIR};${OPENBLAS_INSTALL_DIR}
        -DBUILD_SHARED_LIBS=OFF
        -DCMAKE_INSTALL_PREFIX=<INSTALL_DIR>
        -DVOSK_BUILD_STATIC=ON
        -DOPENFST_INCLUDE_DIR=${OPENFST_INSTALL_DIR}/include
        -DOPENFST_LIBRARY=${OPENFST_INSTALL_DIR}/lib/libfst.a
        -DOPENBLAS_INCLUDE_DIR=${OPENBLAS_INSTALL_DIR}/include
        -DOPENBLAS_LIBRARY=${OPENBLAS_INSTALL_DIR}/lib/libopenblas.a
    BUILD_COMMAND ${CMAKE_COMMAND} --build . --config Release -j${CMAKE_BUILD_PARALLEL_LEVEL}
    INSTALL_COMMAND ${CMAKE_COMMAND} --install .
    INSTALL_BYPRODUCTS ${VOSK_INSTALL_DIR}/lib/libvosk.a
)

# Set VOSK_LIBRARY to the built library
set(VOSK_LIBRARY "${VOSK_INSTALL_DIR}/lib/libvosk.a")
set(VOSK_INCLUDE_DIR "${VOSK_INSTALL_DIR}/include")

# Set output directories for IPK packaging
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/ipkg-root/usr/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/ipkg-root/usr/bin)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/ipkg-root/usr/lib)

# Create interface library for Vosk (dependency order matters)
add_library(vosk_interface INTERFACE)
add_dependencies(vosk_interface vosk_external)
target_include_directories(vosk_interface INTERFACE
    ${VOSK_INCLUDE_DIR}
)

# Main executable
add_executable(vosk_app
    src/main.cpp
    src/luna_bus.cpp
    src/lg_voice_capture.cpp
    src/vosk_recognizer.cpp
    src/ssap_client.cpp
    src/ui_osc.cpp
)

target_include_directories(vosk_app PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(vosk_app PRIVATE
    vosk_interface
    Boost::system
    Boost::json
    SDL2::SDL2
    SDL2_ttf::SDL2_ttf
    ${ALSA_LIBRARY}
    pthread
    dl
    m
)

set_target_properties(vosk_app PROPERTIES
    OUTPUT_NAME Vosk
    INSTALL_RPATH "$ORIGIN/lib"
    BUILD_WITH_INSTALL_RPATH TRUE
)