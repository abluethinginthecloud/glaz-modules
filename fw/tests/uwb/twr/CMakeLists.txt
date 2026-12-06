# Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
# SPDX-License-Identifier: LicenseRef-ABTC-Proprietary

cmake_minimum_required(VERSION 3.20)
project(glaz_twr_host_tests LANGUAGES C)
enable_testing()
add_executable(test_twr test_twr.c ../../../examples/uwb-common/twr.c)
target_include_directories(test_twr PRIVATE ../../../examples/uwb-common)
set_target_properties(test_twr PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(test_twr PRIVATE -Wall -Wextra -Werror -Wconversion -Wsign-conversion -pedantic -UNDEBUG)
elseif(MSVC)
  target_compile_options(test_twr PRIVATE /UNDEBUG)
endif()
add_test(NAME glaz_twr_wire_and_math COMMAND test_twr)
