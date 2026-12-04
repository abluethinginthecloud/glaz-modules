# @file
# @brief CMake build configuration for the Zephyr application.
# @author Javier Longares Abaiz
# @par Contact
# j.longares@abluethinginthecloud.com
# @par Website
# https://abluethinginthecloud.com/
# Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
# SPDX-License-Identifier: LicenseRef-ABTC-Proprietary

cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(glaz_secure_boot)
target_sources(app PRIVATE src/main.c)
