# Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
# SPDX-License-Identifier: LicenseRef-ABTC-Proprietary

if(CONFIG_DW3110)
  zephyr_include_directories(include)
  add_subdirectory(third_party/qorvo-dw3xxx)
  add_subdirectory(drivers/uwb/dw3110)
endif()
