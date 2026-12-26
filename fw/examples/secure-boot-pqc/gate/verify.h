/* Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
 * SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

#define GLAZ_PK_LEN 1952U
#define GLAZ_SIG_LEN 3309U
#define GLAZ_SLOT_LEN 0x100000U
/* A zero length is a parse failure. The caller also runs MCUboot validation. */
size_t glaz_prefix(const uint8_t *image, size_t capacity);
int glaz_verify(const uint8_t *image, size_t capacity, const uint8_t *pk);
