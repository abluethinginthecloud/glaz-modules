# Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
# SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
if(NOT CONFIG_BOOT_GO_HOOKS)
  return()
endif()
if(NOT CONFIG_BOOT_VALIDATE_SLOT0 OR NOT CONFIG_SINGLE_APPLICATION_SLOT OR
   NOT CONFIG_BOOT_SIGNATURE_TYPE_ED25519 OR CONFIG_BOOT_SIGNATURE_TYPE_PURE)
  message(FATAL_ERROR "Expected Ed25519 on every boot, single slot")
endif()
file(TO_CMAKE_PATH "$ENV{GLAZ_PQC_HOME}" lab)
set(ml "${lab}/mldsa-native/mldsa")
if(NOT EXISTS "${lab}/glaz_pub.h" OR NOT EXISTS "${ml}/mldsa_native.c")
  message(FATAL_ERROR "Run lab.py init and set GLAZ_PQC_HOME as described in README.md")
endif()
find_package(Git REQUIRED)
execute_process(COMMAND ${GIT_EXECUTABLE} -C "${lab}/mldsa-native" rev-parse HEAD
                OUTPUT_VARIABLE revision OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT revision STREQUAL "fa0b153bbb8a7adfec9ffa8164ed019f9e8a5d70")
  message(FATAL_ERROR "Unexpected mldsa-native revision")
endif()
execute_process(COMMAND ${GIT_EXECUTABLE} -C "${lab}/mldsa-native" status --porcelain -- mldsa
                OUTPUT_VARIABLE edited RESULT_VARIABLE result OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT result EQUAL 0 OR NOT "${edited}" STREQUAL "")
  message(FATAL_ERROR "Use a clean mldsa-native source tree")
endif()
zephyr_library_named(glaz_pqc_gate)
zephyr_library_sources(hook.c verify.c "${ml}/mldsa_native.c")
zephyr_library_include_directories("${lab}" "${ml}"
    "${ZEPHYR_MCUBOOT_MODULE_DIR}/boot/bootutil/include"
    "${ZEPHYR_MCUBOOT_MODULE_DIR}/boot/zephyr/include")
zephyr_library_compile_definitions(MLD_CONFIG_PARAMETER_SET=65
    MLD_CONFIG_NO_KEYPAIR_API MLD_CONFIG_NO_SIGN_API MLD_CONFIG_NO_RANDOMIZED_API)
zephyr_library_link_libraries(MCUBOOT_BOOTUTIL)
