/* Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
 * SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
 */
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

int main(void)
{
    while (1) {
        printk("GLAZ_APP alive uptime_ms=%u\n", k_uptime_get_32());
        k_sleep(K_SECONDS(2));
    }
    return 0;
}
