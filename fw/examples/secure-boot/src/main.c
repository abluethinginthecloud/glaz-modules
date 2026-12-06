/**
 * @file
 * @brief Minimal Secure Boot application with periodic RTT heartbeat.
 * @author Javier Longares Abaiz
 * @par Contact
 * j.longares@abluethinginthecloud.com
 * @par Website
 * https://abluethinginthecloud.com/
 * Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
 * SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
 */

#include <stdbool.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#if !defined(CONFIG_BOOTLOADER_MCUBOOT)
#error "This example requires the authenticated sysbuild boot chain."
#endif

/** @brief Heartbeat period in seconds. */
#define HEARTBEAT_INTERVAL_SECONDS (5)

/**
 * @brief Report authenticated application execution through RTT.
 * @details The application thread intentionally runs for the device lifetime.
 * @return This function does not return during normal operation.
 */
int main(void)
{
    printk("Glaz Secure Boot example: application started\n");

    while (true) {
        /* Remaining sleep duration is not needed in this heartbeat demo. */
        (void)k_sleep(K_SECONDS(HEARTBEAT_INTERVAL_SECONDS));
        printk("Glaz Secure Boot: application running\n");
    }
}
