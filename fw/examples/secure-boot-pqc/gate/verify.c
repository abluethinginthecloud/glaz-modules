/* Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
 * SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
 */
#include "verify.h"
#include "mldsa_native.h"

_Static_assert(MLDSA65_BYTES == GLAZ_SIG_LEN, "ML-DSA-65 signature size");
_Static_assert(MLDSA65_PUBLICKEYBYTES == GLAZ_PK_LEN, "ML-DSA-65 key size");

static unsigned le16(const uint8_t *p)
{
    return p[0] | ((unsigned)p[1] << 8);
}

static uint32_t le32(const uint8_t *p)
{
    return le16(p) | ((uint32_t)le16(p + 2) << 16);
}

/* MCUboot v1 little-endian image, XIP, normal TLVs, then a fixed-size
 * detached signature. Use subtraction checks before every addition. */
size_t glaz_prefix(const uint8_t *p, size_t cap)
{
    if (!p || cap < 32 + 4 + GLAZ_SIG_LEN || cap > GLAZ_SLOT_LEN ||
        le32(p) != 0x96f3b83dU || le32(p + 16) != 0) {
        return 0;
    }
    const size_t limit = cap - GLAZ_SIG_LEN;
    const size_t header = le16(p + 8);
    const size_t protected_len = le16(p + 10);
    const uint32_t body = le32(p + 12);
    if (header < 32 || header > limit || body < 8 || body > limit - header) {
        return 0;
    }
    size_t off = header + body;
    if (protected_len != 0) {
        if (protected_len < 4 || protected_len > limit - off ||
            le16(p + off) != 0x6908 || le16(p + off + 2) != protected_len) {
            return 0;
        }
        off += protected_len;
    }
    if (limit - off < 4 || le16(p + off) != 0x6907) {
        return 0;
    }
    const size_t len = le16(p + off + 2);
    return (len >= 4 && len <= limit - off) ? off + len : 0;
}

int glaz_verify(const uint8_t *image, size_t capacity, const uint8_t *pk)
{
    static const uint8_t context[] = "ABTC-GLAZ-NRF54L15-MCUBOOT-V1";
    size_t n = glaz_prefix(image, capacity);
    if (!n || !pk) {
        return -1;
    }
    return PQCP_MLDSA_NATIVE_MLDSA65_verify(image + n, image, n,
                                             context, sizeof(context) - 1, pk);
}
