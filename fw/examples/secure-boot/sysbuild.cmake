# @file
# @brief Build-time checks of the authenticated boot configuration.
# @author Javier Longares Abaiz
# @par Contact
# j.longares@abluethinginthecloud.com
# @par Website
# https://abluethinginthecloud.com/
# Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
# SPDX-License-Identifier: LicenseRef-ABTC-Proprietary

# Reject an incomplete chain or unexpected permanent protection policy.
if(NOT SB_CONFIG_SECURE_BOOT_APPCORE OR NOT SB_CONFIG_BOOTLOADER_MCUBOOT)
  message(FATAL_ERROR "Both NSIB and MCUboot are required.")
endif()
if(SB_CONFIG_SECURE_BOOT_BOOTCONF_LOCK_WRITES OR
   SB_CONFIG_APPROTECT_LOCK OR SB_CONFIG_SECURE_APPROTECT_LOCK)
  message(FATAL_ERROR "Permanent locking is not part of this development example.")
endif()
if(NOT SB_CONFIG_APPROTECT_DISABLE OR NOT SB_CONFIG_SECURE_APPROTECT_DISABLE)
  message(FATAL_ERROR "This development example must remain debuggable.")
endif()
if(SB_CONFIG_SECURE_BOOT_GENERATE_DEFAULT_KMU_KEYFILE OR
   SB_CONFIG_MCUBOOT_GENERATE_DEFAULT_KEY_FILE)
  message(FATAL_ERROR "Use the explicit, locally generated verification keyfile.")
endif()
if(NOT SB_CONFIG_SECURE_BOOT_SIGNING_KEY_FILE OR
   NOT SB_CONFIG_BOOT_SIGNATURE_KEY_FILE)
  message(FATAL_ERROR "Explicit signing keys are required.")
endif()
