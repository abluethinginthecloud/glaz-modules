# Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
# SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(glaz_pqc)
target_sources(app PRIVATE src/main.c)

# NCS 3.3.0 has already assembled the runner YAML by this point. Zephyr
# emits it at generation time from this target property. Redirect only the
# app runner's HEX, keeping the ELF and Nordic signing outputs intact.
get_target_property(glaz_yaml runners_yaml_props_target yaml_contents)
if(NOT glaz_yaml MATCHES "\n  hex_file: [^\n]+")
  message(FATAL_ERROR "Expected a HEX runner entry for Glaz hybrid flashing")
endif()
string(REGEX REPLACE "\n  hex_file: [^\n]+" "\n  hex_file: glaz-flash.hex"
       glaz_yaml "${glaz_yaml}")
set_target_properties(runners_yaml_props_target PROPERTIES
  hex_file "glaz-flash.hex" yaml_contents "${glaz_yaml}")
