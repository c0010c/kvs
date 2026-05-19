cmake_minimum_required(VERSION 3.6.3)

project(kvs_pic_vendor LANGUAGES C)

find_package(Threads REQUIRED)

set(KVS_PIC_VENDOR_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")

file(GLOB PIC_UTILS_SOURCE_FILES
    "${KVS_PIC_VENDOR_ROOT}/src/utils/src/*.c")

file(GLOB PIC_STATE_SOURCE_FILES
    "${KVS_PIC_VENDOR_ROOT}/src/state/src/*.c")

set(KVS_PIC_INCLUDE_DIRS
    "${KVS_PIC_VENDOR_ROOT}/src/common/include"
    "${KVS_PIC_VENDOR_ROOT}/src/client/include"
    "${KVS_PIC_VENDOR_ROOT}/src/utils/include"
    "${KVS_PIC_VENDOR_ROOT}/src/state/include"
    "${KVS_PIC_VENDOR_ROOT}/src/mkvgen/include"
    "${KVS_PIC_VENDOR_ROOT}/src/heap/include"
    "${KVS_PIC_VENDOR_ROOT}/src/view/include"
    "${KVS_PIC_VENDOR_ROOT}/src/trace/include")

add_library(kvspicUtils ${LINKAGE} ${PIC_UTILS_SOURCE_FILES})
target_include_directories(kvspicUtils PUBLIC ${KVS_PIC_INCLUDE_DIRS})
target_link_libraries(kvspicUtils PUBLIC ${CMAKE_DL_LIBS} Threads::Threads)

if(UNIX AND NOT APPLE)
  target_link_libraries(kvspicUtils PUBLIC rt)
endif()

add_library(kvspicState ${LINKAGE} ${PIC_STATE_SOURCE_FILES})
target_include_directories(kvspicState PUBLIC ${KVS_PIC_INCLUDE_DIRS})
target_link_libraries(kvspicState PUBLIC kvspicUtils)

install(TARGETS kvspicUtils kvspicState
        LIBRARY DESTINATION lib
        ARCHIVE DESTINATION lib)

foreach(PIC_INCLUDE_DIR ${KVS_PIC_INCLUDE_DIRS})
  install(DIRECTORY "${PIC_INCLUDE_DIR}/"
          DESTINATION include)
endforeach()
