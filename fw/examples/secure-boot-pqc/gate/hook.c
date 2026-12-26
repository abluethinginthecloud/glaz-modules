/* Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
 * SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
 */
#include <zephyr/kernel.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/sys/printk.h>
#include <bootutil/boot_hooks.h>
#include <bootutil/image.h>
#include "verify.h"
#include "glaz_pub.h"

BUILD_ASSERT(sizeof(glaz_pk) == GLAZ_PK_LEN);
BUILD_ASSERT(FIXED_PARTITION_SIZE(slot0_partition) == GLAZ_SLOT_LEN);
BUILD_ASSERT(FIXED_PARTITION_OFFSET(slot0_partition) == 0x40000);
BUILD_ASSERT(CONFIG_FLASH_BASE_ADDRESS == 0);

static unsigned stack_free(void)
{
    size_t free_bytes = 0;
    if (k_thread_stack_space_get(k_current_get(), &free_bytes) != 0) {
        return UINT32_MAX;
    }
    return (unsigned)free_bytes;
}

/* Called instead of the default boot_go call. Never return the fallback
 * sentinel: failure of either verifier must prevent handoff. */
fih_ret boot_go_hook(struct boot_rsp *rsp)
{
    FIH_DECLARE(classic, FIH_FAILURE);
    const uint32_t t0 = k_cycle_get_32();
    FIH_CALL(boot_go, classic, rsp);
    const uint32_t t1 = k_cycle_get_32();
    const unsigned free1 = stack_free();
    int pq = -1;
    size_t n = 0;
    uint32_t pq_ticks = 0;
    const int ed_ok = FIH_EQ(classic, FIH_SUCCESS);
    const int selected = ed_ok && rsp->br_hdr != NULL &&
                         rsp->br_image_off == FIXED_PARTITION_OFFSET(slot0_partition);
    if (selected) {
        const uint8_t *image = (const uint8_t *)(uintptr_t)rsp->br_image_off;
        n = glaz_prefix(image, GLAZ_SLOT_LEN);
        const uint32_t start = k_cycle_get_32();
        pq = glaz_verify(image, GLAZ_SLOT_LEN, glaz_pk);
        pq_ticks = k_cycle_get_32() - start;
    }
    const unsigned free2 = stack_free();
    const unsigned elapsed = k_uptime_get_32();
    const int allow = selected && n != 0 && pq == 0;
    /* Emit after timing, before application RTT initialization. */
    k_sleep(K_MSEC(1000));
    printk("GLAZ_BOOT v=1 ed_ok=%d selected=%d pq_rc=%d decision=%s\n",
           ed_ok, selected, pq, allow ? "ACCEPT" : "REJECT");
    printk("GLAZ_SIZE prefix_B=%u payload_B=%u pk_B=%u sig_B=%u slot_B=%u\n",
           (unsigned)n, selected ? (unsigned)rsp->br_hdr->ih_img_size : 0U,
           GLAZ_PK_LEN, GLAZ_SIG_LEN, GLAZ_SLOT_LEN);
    printk("GLAZ_TIME timer_Hz=%u boot_go_ticks=%u pq_ticks=%u boot_go_us=%u pq_us=%u decision_ms=%u\n",
           (unsigned)sys_clock_hw_cycles_per_sec(), t1 - t0, pq_ticks,
           k_cyc_to_us_floor32(t1 - t0), k_cyc_to_us_floor32(pq_ticks), elapsed);
    printk("GLAZ_STACK configured_B=%u free_after_boot_go_B=%u free_after_pq_B=%u\n",
           (unsigned)CONFIG_MAIN_STACK_SIZE, free1, free2);

    /* Debugger attach window, excluded from the measurement. */
    k_sleep(K_MSEC(3000));
    if (!allow || FIH_NOT_EQ(classic, FIH_SUCCESS)) {
        FIH_RET(FIH_FAILURE);
    }
    FIH_RET(FIH_SUCCESS);
}
