cmake_minimum_required(VERSION 3.6.3)

project(KinesisVideoWebRTCTransportExamples LANGUAGES C)

find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBWEBSOCKETS libwebsockets)

if (NOT LIBWEBSOCKETS_FOUND)
  message(STATUS "libwebsockets was not found; building the example-only dependency from source.")
  string(REPLACE ";" "|" MBEDTLS_LIBRARIES_ALT_SEP "${MBEDTLS_LIBRARIES}")
  set(BUILD_ARGS
      -DBUILD_STATIC_LIBS=${BUILD_STATIC_LIBS}
      -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
      -DUSE_OPENSSL=${USE_OPENSSL}
      -DUSE_MBEDTLS=${USE_MBEDTLS}
      -DLWS_OPENSSL_CRYPTO_LIBRARY=${OPENSSL_CRYPTO_LIBRARY}
      -DLWS_OPENSSL_SSL_LIBRARY=${OPENSSL_SSL_LIBRARY}
      -DLWS_OPENSSL_INCLUDE_DIRS=${OPENSSL_INCLUDE_DIR}
      -DLWS_MBEDTLS_INCLUDE_DIRS=${MBEDTLS_INCLUDE_DIRS}
      -DLWS_MBEDTLS_LIBRARIES=${MBEDTLS_LIBRARIES_ALT_SEP}
      -DCMAKE_C_FLAGS=${CMAKE_C_FLAGS})
  build_dependency(websockets ${BUILD_ARGS})
  set(ENV{PKG_CONFIG_PATH} "$ENV{PKG_CONFIG_PATH}:${OPEN_SRC_INSTALL_PREFIX}/lib/pkgconfig")
  pkg_check_modules(LIBWEBSOCKETS REQUIRED libwebsockets)
endif()

include_directories(${OPEN_SRC_INSTALL_PREFIX}/include)
include_directories(${OPEN_SRC_INCLUDE_DIRS})
include_directories(${LIBWEBSOCKETS_INCLUDE_DIRS})
link_directories(${OPEN_SRC_INSTALL_PREFIX}/lib)
link_directories(${LIBWEBSOCKETS_LIBRARY_DIRS})

add_executable(transportWebSocketSignalingExample websocket_signaling_example.c)
target_link_libraries(
  transportWebSocketSignalingExample
  kvsWebrtcClient
  ${LIBWEBSOCKETS_LIBRARIES})

add_executable(transportLocalViewerDeviceExample local_viewer_device_example.c)
target_link_libraries(
  transportLocalViewerDeviceExample
  kvsWebrtcClient
  ${LIBWEBSOCKETS_LIBRARIES}
  ${CMAKE_THREAD_LIBS_INIT})

install(TARGETS transportWebSocketSignalingExample transportLocalViewerDeviceExample RUNTIME DESTINATION bin)
