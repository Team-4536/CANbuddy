# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

# Module settings live here so builds need only the board
# (xiao_rp2040/rp2040); sysbuild needs that before this file runs.
list(APPEND ZEPHYR_EXTRA_MODULES
    ${CMAKE_CURRENT_LIST_DIR}/hal_rpi_pico
    ${CMAKE_CURRENT_LIST_DIR}/pixlib
)
# pixlib's module.yml uses cmake-ext; its glue is in modules/
list(APPEND MODULE_EXT_ROOT ${CMAKE_CURRENT_LIST_DIR})

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(CANbuddy)

file(GLOB SRC_FILES
    "src/*.cpp" "src/*.c"
)
target_sources(app PRIVATE ${SRC_FILES})
