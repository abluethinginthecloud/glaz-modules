# @file
# @brief Sysbuild configuration resolving local development signing identities.
# @author Javier Longares Abaiz
# @par Contact
# j.longares@abluethinginthecloud.com
# @par Website
# https://abluethinginthecloud.com/
# Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
# SPDX-License-Identifier: LicenseRef-ABTC-Proprietary

cmake_minimum_required(VERSION 3.20.0)

# Keep the signing identities stable across CLI and VS Code builds.
# Never generate a new key implicitly during a firmware build.
if(WIN32 AND DEFINED ENV{USERPROFILE})
  set(GLAZ_KEY_DIR "$ENV{USERPROFILE}/.abtc/glaz/secure-boot-dev")
elseif(DEFINED ENV{HOME})
  set(GLAZ_KEY_DIR "$ENV{HOME}/.abtc/glaz/secure-boot-dev")
else()
  message(FATAL_ERROR "Cannot resolve the user's home directory.")
endif()
file(TO_CMAKE_PATH "${GLAZ_KEY_DIR}" GLAZ_KEY_DIR)
set(GLAZ_B0_KEY "${GLAZ_KEY_DIR}/nsib-ed25519.pem")
set(GLAZ_APP_KEY "${GLAZ_KEY_DIR}/application-ed25519.pem")
foreach(key IN ITEMS "${GLAZ_B0_KEY}" "${GLAZ_APP_KEY}")
  if(NOT EXISTS "${key}")
    message(FATAL_ERROR "Missing development signing key. Run scripts/generate-keys.py.")
  endif()
endforeach()

set(SB_CONFIG_SECURE_BOOT_SIGNING_KEY_FILE
    "\"${GLAZ_B0_KEY}\"" CACHE STRING "Glaz NSIB signing key" FORCE)
set(SB_CONFIG_BOOT_SIGNATURE_KEY_FILE
    "\"${GLAZ_APP_KEY}\"" CACHE STRING "Glaz application signing key" FORCE)

find_package(Sysbuild REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(sysbuild LANGUAGES)
