/**
 * @file
 * @brief Glaz BLE FOTA external flash demonstration, application version 1.
 * @author Javier Longares Abaiz
 * @par Contact
 * j.longares@abluethinginthecloud.com
 * @par Website
 * https://abluethinginthecloud.com/
 * Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
 * SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
 */

#include <zephyr/sys/printk.h>
#include "fota_ble.h"

/**
 * @def ENABLE_FOTA_BLE
 * @brief Enable automatic activation of BLE FOTA at application startup.
 * @details Set to 0 to activate FOTA later by calling fota_ble_start()
 *          from a normal application thread. Valid values are 0 and 1.
 */
#ifndef ENABLE_FOTA_BLE
#define ENABLE_FOTA_BLE 1
#endif

#if ((ENABLE_FOTA_BLE != 0) && (ENABLE_FOTA_BLE != 1))
#error "ENABLE_FOTA_BLE must be 0 or 1."
#endif

/**
 * @brief Print the application identity and optionally start BLE FOTA.
 * @retval 0 Initialization finished; Zephyr continues running.
 * @note A startup error is reported to RTT without terminating the system.
 */
int main(void)
{
    printk("This is v1 ble-fota external-flash example.\n"
           "A Blue Thing In The Cloud\n"
           "When Technology Becomes Art\n");

    /* Deliberate compile-time constant for the deferred-start demonstration. */
    if (ENABLE_FOTA_BLE == 1) {
        const int err = fota_ble_start();

        if (err != 0) {
            printk("BLE FOTA start failed: %d\n", err);
        }
    }

    return 0;
}
