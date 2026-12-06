# Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
# SPDX-License-Identifier: LicenseRef-ABTC-Proprietary

zephyr_library_named(glaz_dw3110)
zephyr_library_sources(dw3110.c)
zephyr_library_include_directories(../../../third_party/qorvo-dw3xxx/dwt_uwb_driver)
