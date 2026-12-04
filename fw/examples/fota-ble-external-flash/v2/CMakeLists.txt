# @file
# @brief CMake build configuration for the Zephyr BLE FOTA application.
# @author Javier Longares Abaiz
# @par Contact
# j.longares@abluethinginthecloud.com
# @par Website
# https://abluethinginthecloud.com/
# Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
# SPDX-License-Identifier: LicenseRef-ABTC-Proprietary

cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(glaz_fota_ble_external_flash)
target_sources(app PRIVATE src/main.c src/fota_ble.c src/fota_storage.c)
