/**
 * @file
 * @brief Read-only runtime preflight of the external SPI NOR update slot.
 * @author Javier Longares Abaiz
 * @par Contact
 * j.longares@abluethinginthecloud.com
 * @par Website
 * https://abluethinginthecloud.com/
 * Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
 * SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
 */

#include "fota_storage.h"

#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/sys/printk.h>

/**
 * @brief Check the reservation against the backing flash's reported capacity.
 * @param[in] area Open, ready external flash area.
 * @param[out] capacity Detected physical capacity in bytes on success.
 * @retval 0 The reservation fits the physical flash.
 * @return A negative errno if the size cannot be obtained or the area is invalid.
 */
static int validate_capacity(const struct flash_area *area, uint64_t *capacity)
{
    const struct device *dev = flash_area_get_device(area);
    int result = flash_get_size(dev, capacity);

    if (result == 0) {
        if ((area->fa_off < 0) || (area->fa_size == 0U)) {
            result = -EINVAL;
        } else {
            const uint64_t offset = (uint64_t)area->fa_off;
            const uint64_t length = (uint64_t)area->fa_size;

            /* Check before subtraction to avoid underflow. */
            if ((offset > *capacity) || (length > (*capacity - offset))) {
                result = -ENOSPC;
            }
        }
    }

    return result;
}

/**
 * @brief Check alignment to the backing device's logical erase-page layout.
 * @param[in] area Open flash area.
 * @param[out] sector_size Logical page size in bytes on success.
 * @retval 0 The area starts on a page boundary and contains whole pages.
 * @return A negative errno if the area or page layout is invalid.
 * @note Both drivers used by this example expose uniform logical page layouts.
 */
static int validate_alignment(const struct flash_area *area, size_t *sector_size)
{
    struct flash_pages_info page = {0};
    int result = flash_get_page_info_by_offs(flash_area_get_device(area),
                                             area->fa_off, &page);

    if (result == 0) {
        if ((page.start_offset != area->fa_off) ||
            (page.size == 0U) || (area->fa_size == 0U)) {
            result = -EINVAL;
        } else if ((area->fa_size % page.size) != 0U) {
            result = -EINVAL;
        } else {
            *sector_size = page.size;
        }
    }

    return result;
}

/**
 * @brief Verify the example's swap-using-move partition geometry.
 * @param[in] primary Open internal application area.
 * @param[in] secondary Open external update area.
 * @retval 0 Both areas have compatible sectors and the primary is one sector larger.
 * @return A negative errno if the selected layout is incompatible.
 * @note These are algorithm constraints, not a physical NOR capacity requirement.
 */
static int validate_swap_layout(const struct flash_area *primary,
                                const struct flash_area *secondary)
{
    size_t primary_sector = 0U;
    size_t secondary_sector = 0U;
    int result = validate_alignment(primary, &primary_sector);

    if (result == 0) {
        result = validate_alignment(secondary, &secondary_sector);
    }

    if (result == 0) {
        if ((flash_area_get_device(primary) == flash_area_get_device(secondary)) ||
            (primary_sector != secondary_sector) ||
            (primary->fa_size <= secondary->fa_size)) {
            result = -EINVAL;
        } else if ((primary->fa_size - secondary->fa_size) != primary_sector) {
            result = -EINVAL;
        } else {
            /* The partition geometry matches this example's swap mode. */
        }
    }

    return result;
}

/**
 * @brief Check the secondary flash area before starting the update transport.
 * @retval 0 The external reservation can be used by the configured swap mode.
 * @return A negative errno on failure.
 * @see fota_storage.h
 */
int fota_storage_validate(void)
{
    const struct flash_area *primary = NULL;
    const struct flash_area *secondary = NULL;
    uint64_t capacity = 0U;
    int result = flash_area_open(FIXED_PARTITION_ID(slot1_partition), &secondary);

    if (result == 0) {
        result = validate_capacity(secondary, &capacity);

        if (result == 0) {
            result = flash_area_open(FIXED_PARTITION_ID(slot0_partition), &primary);

            if (result == 0) {
                result = validate_swap_layout(primary, secondary);
                flash_area_close(primary);
            }
        }

        if (result == 0) {
            printk("External FOTA slot ready: capacity=%llu bytes, offset=%llu bytes, slot=%llu bytes\n",
                   (unsigned long long)capacity,
                   (unsigned long long)secondary->fa_off,
                   (unsigned long long)secondary->fa_size);
        }

        flash_area_close(secondary);
    }

    if (result != 0) {
        printk("External FOTA slot validation failed: %d\n", result);
    }

    return result;
}
