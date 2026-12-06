# Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
# SPDX-License-Identifier: LicenseRef-ABTC-Proprietary

cmake_minimum_required(VERSION 3.20.0)
get_filename_component(GLAZ_FW_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
list(APPEND ZEPHYR_EXTRA_MODULES "${GLAZ_FW_ROOT}")
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(glaz_uwb_responder)
target_sources(app PRIVATE src/main.c ../uwb-common/twr.c ../uwb-common/twr_radio.c)
target_include_directories(app PRIVATE ../uwb-common)
