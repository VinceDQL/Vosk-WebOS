cmake_minimum_required(VERSION 3.20)
project(Vosk VERSION 1.0.0 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fexceptions")

# Find system dependencies
# SDL2 and SDL2_ttf are cross-built from source in CI (see build.yml) and
# located via CMAKE_PREFIX_PATH; webOS provides SDL2 at runtime on the TV.
find_package(SDL2 REQUIRED)
find_package(SDL2_ttf REQUIRED)

find_package(Boost 1.70 REQUIRED COMPONENTS system json)
set(Boost_USE_STATIC_LIBS OFF)
set(Boost_USE_MULTITHREADED ON)
find_package(ALSA REQUIRED)

# OpenSSL: find via CMake with multiarch hints for cross-compilation
# For Debian multiarch, libraries are in /usr/lib/aarch64-linux-gnu
find_path(OPENSSL_INCLUDE_DIR NAMES openssl/ssl.h PATHS /usr/include)
find_library(OPENSSL_SSL_LIB NAMES ssl PATHS /usr/lib/aarch64-linux-gnu /usr/lib)
find_library(OPENSSL_CRYPTO_LIB NAMES crypto PATHS /usr/lib/aarch64-linux-gnu /usr/lib)

if(NOT OPENSSL_INCLUDE_DIR OR NOT OPENSSL_SSL_LIB OR NOT OPENSSL_CRYPTO_LIB)
  message(FATAL_ERROR "OpenSSL not found - check install and multiarch paths")
endif()

add_library(OpenSSL::SSL SHARED IMPORTED GLOBAL)
set_target_properties(OpenSSL::SSL PROPERTIES
    IMPORTED_LOCATION "${OPENSSL_SSL_LIB}"
    INTERFACE_INCLUDE_DIRECTORIES "${OPENSSL_INCLUDE_DIR}/.."
)

add_library(OpenSSL::Crypto SHARED IMPORTED GLOBAL)
set_target_properties(OpenSSL::Crypto PROPERTIES
    IMPORTED_LOCATION "${OPENSSL_CRYPTO_LIB}"
    INTERFACE_INCLUDE_DIRECTORIES "${OPENSSL_INCLUDE_DIR}/.."
)

# Vosk - official prebuilt aarch64 library (max GLIBC_2.17, fits webOS TVs)
set(VOSK_VERSION "0.3.45")
set(VOSK_PREBUILT_URL "https://github.com/alphacep/vosk-api/releases/download/v${VOSK_VERSION}/vosk-linux-aarch64-${VOSK_VERSION}.zip")

set(DEPS_PREFIX "${CMAKE_BINARY_DIR}/deps")
set(VOSK_INSTALL_DIR "${DEPS_PREFIX}/vosk-prebuilt")

find_program(UNZIP_EXE unzip REQUIRED)
if(NOT EXISTS ${VOSK_LIBRARY})
  file(DOWNLOAD ${VOSK_PREBUILT_URL} ${DEPS_PREFIX}/vosk-prebuilt.zip SHOW_PROGRESS)
  file(ARCHIVE_EXTRACT INPUT ${DEPS_PREFIX}/vosk-prebuilt.zip DESTINATION ${DEPS_PREFIX})
  file(RENAME ${DEPS_PREFIX}/vosk-linux-aarch64-${VOSK_VERSION} ${VOSK_INSTALL_DIR})
endif()

set(VOSK_LIBRARY "${VOSK_INSTALL_DIR}/libvosk.so")
set(VOSK_INCLUDE_DIR "${VOSK_INSTALL_DIR}")

# Set output directories for IPK packaging
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/ipkg-root/usr/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/ipkg-root/usr/bin)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/ipkg-root/usr/lib)

# Interface library for Vosk prebuilt headers + library
add_library(vosk_interface INTERFACE)
target_include_directories(vosk_interface INTERFACE ${VOSK_INCLUDE_DIR})
target_link_libraries(vosk_interface INTERFACE ${VOSK_LIBRARY})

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
    ALSA::ALSA
    OpenSSL::SSL
    OpenSSL::Crypto
    pthread
    dl
    m
)

add_custom_command(TARGET vosk_app POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${VOSK_LIBRARY} $<TARGET_FILE_DIR:vosk_app>/libvosk.so
)

set_target_properties(vosk_app PROPERTIES
    OUTPUT_NAME Vosk
    INSTALL_RPATH "$ORIGIN/lib"
    BUILD_WITH_INSTALL_RPATH TRUE
)