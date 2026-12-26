# Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
# SPDX-License-Identifier: LicenseRef-ABTC-Proprietary

# Configure both domains before Sysbuild discovers boards, modules and Kconfig.
# Derive these paths from the public checkout, including in VS Code.
get_filename_component(glaz_fw "${APP_DIR}/../.." ABSOLUTE)
foreach(root BOARD_ROOT DTS_ROOT EXTRA_ZEPHYR_MODULES)
  if(root STREQUAL "EXTRA_ZEPHYR_MODULES")
    list(PREPEND ${root} "${APP_DIR}/gate")
  else()
    list(PREPEND ${root} "${glaz_fw}")
  endif()
  list(REMOVE_DUPLICATES ${root})
  set(${root} "${${root}}" CACHE STRING "Glaz Sysbuild search paths" FORCE)
endforeach()

file(TO_CMAKE_PATH "$ENV{GLAZ_PQC_HOME}" glaz_lab)
if(NOT glaz_lab OR NOT EXISTS "${glaz_lab}/ed25519.pem")
  message(FATAL_ERROR "Set GLAZ_PQC_HOME and run lab.py init before configuring Sysbuild")
endif()
# Zephyr writes SB_CONFIG_* cache values verbatim to extra_kconfig_options.conf.
# Kconfig string values require literal double quotes, including on Windows.
set(SB_CONFIG_BOOT_SIGNATURE_KEY_FILE "\"${glaz_lab}/ed25519.pem\""
    CACHE STRING "Quoted lab signing key path for Kconfig" FORCE)

find_package(Sysbuild REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(sysbuild LANGUAGES)

if(CMAKE_HOST_WIN32)
  set(glaz_python "${glaz_lab}/venv/Scripts/python.exe")
else()
  set(glaz_python "${glaz_lab}/venv/bin/python")
endif()
if(NOT glaz_lab OR NOT EXISTS "${glaz_python}" OR NOT EXISTS "${glaz_lab}/ml65.seed")
  message(FATAL_ERROR "Set GLAZ_PQC_HOME and prepare the signing environment and keys (see README.md)")
endif()

get_filename_component(glaz_app "${APP_DIR}" NAME)
if(NOT TARGET mcuboot OR NOT TARGET "${glaz_app}")
  message(FATAL_ERROR "Hybrid signing requires both MCUboot and the main application")
endif()

set(glaz_valid "${CMAKE_BINARY_DIR}/glaz-hybrid.hex")
set(glaz_negative "${CMAKE_BINARY_DIR}/negative-invalid-pq.hex")

# domains.yaml evaluates BUILD_ONLY at generation time. The app runner
# programs both regions in one operation, so skip a second MCUboot flash.
set_property(TARGET mcuboot PROPERTY BUILD_ONLY TRUE)
set(glaz_flash "${CMAKE_BINARY_DIR}/${glaz_app}/zephyr/glaz-flash.hex")
option(GLAZ_TEST_INVALID_PQ "Flash a deliberately invalid ML-DSA signature" OFF)
if(GLAZ_TEST_INVALID_PQ)
  set(glaz_selected "${glaz_negative}")
  set(glaz_mode "INVALID_PQ")
  message(WARNING "Glaz negative test enabled. Expected result is REJECT.")
else()
  set(glaz_selected "${glaz_valid}")
  set(glaz_mode "VALID")
endif()

# Remove stale images before either domain starts, including on incremental builds.
add_custom_target(glaz_clear_hex
  COMMAND "${CMAKE_COMMAND}" -E rm -f "${glaz_flash}" "${glaz_valid}" "${glaz_negative}"
  VERBATIM)
add_dependencies(mcuboot glaz_clear_hex)
add_dependencies(${glaz_app} glaz_clear_hex)

# Always check the current keys and both artifacts. Propagate signing failures
# to the IDE. Only the lab venv has the signing dependencies.
add_custom_target(glaz_hybrid ALL
  # nRF Connect exports its own Python paths. Isolate only this subprocess
  # so its native cryptography bindings match the lab interpreter.
  COMMAND "${CMAKE_COMMAND}" -E env --unset=PYTHONHOME --unset=PYTHONPATH
          --unset=PYTHONUSERBASE --unset=__PYVENV_LAUNCHER__
          "GLAZ_PQC_HOME=${glaz_lab}"
          "${glaz_python}" -I "${APP_DIR}/lab.py" pack --build "${CMAKE_BINARY_DIR}"
  COMMAND "${CMAKE_COMMAND}" -E copy "${glaz_selected}" "${glaz_flash}"
  COMMAND "${CMAKE_COMMAND}" -E echo "GLAZ_FLASH mode=${glaz_mode} file=${glaz_flash}"
  BYPRODUCTS "${glaz_valid}" "${glaz_negative}" "${glaz_flash}"
  COMMENT "Signing Glaz firmware with ML-DSA-65 and generating both test images"
  VERBATIM)
add_dependencies(glaz_hybrid mcuboot ${glaz_app})
