# Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
# SPDX-License-Identifier: LicenseRef-ABTC-Proprietary

# Build only the pinned DW3000 silicon HAL. All host SPI/GPIO/IRQ functions
# are provided by the native Glaz DW3110 device driver, not the upstream port.
zephyr_library_named(qorvo_dw3xxx_hal)
zephyr_library_sources(
  platform/deca_compat.c
  dwt_uwb_driver/deca_interface.c
  dwt_uwb_driver/deca_rsl.c
  dwt_uwb_driver/lib/qmath/src/qmath.c
  dwt_uwb_driver/dw3000/dw3000_device.c
)
zephyr_library_include_directories(platform dwt_uwb_driver dwt_uwb_driver/lib/qmath/include)
zephyr_library_compile_definitions(CONFIG_DW3000_CHIP_DW3000=1)
