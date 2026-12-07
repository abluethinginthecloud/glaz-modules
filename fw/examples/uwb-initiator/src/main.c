/*
 * Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
 * SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
 */

/** @file
 * @brief Glaz BIG UWB initiator: four-frame asymmetric double-sided ranging.
 */
#include <errno.h>
#include <stdint.h>
#include <glaz/drivers/dw3110.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/kernel.h>
#include <zephyr/random/random.h>
#include <zephyr/sys/printk.h>
#include "twr_radio.h"

/** Target start-to-start period: approximately 60 exchanges/s. */
#define TWR_INTERVAL_US 16667U

/** Device described by the BIG board, with no hard-coded SPI/GPIO pins. */
static const struct device *const radio = DEVICE_DT_GET(DT_NODELABEL(dw3110));

/**
 * @brief Collect six actual RF timestamps in a single initiator exchange.
 * @param exchange Exchange identifier.
 * @param[out] distance_mm Valid distance on success only.
 * @param[out] stage Last operation, for RTT diagnostics.
 * @return 0 or negative errno; no stale measurement is emitted on error.
 */
static int range_once(uint32_t exchange, uint32_t *distance_mm, const char **stage)
{
	const uint16_t self = (uint16_t)CONFIG_GLAZ_UWB_INITIATOR_ID;
	const uint16_t peer = (uint16_t)CONFIG_GLAZ_UWB_RESPONDER_ID;
	struct twr_triplet local;
	struct twr_message message;
	uint64_t report_rx;
	int ret;

	*stage = "POLL TX";
	ret = twr_send(radio, TWR_POLL, self, peer, exchange, NULL, &local.poll);
	if (ret == 0) {
		*stage = "RESPONSE RX";
		ret = twr_receive(radio, TWR_RESPONSE, peer, self, true, exchange,
				  TWR_PEER_TIMEOUT_MS, &message, &local.response);
	}
	if (ret == 0) {
		k_msleep(TWR_TURNAROUND_MS);
		*stage = "FINAL TX";
		ret = twr_send(radio, TWR_FINAL, self, peer, exchange, NULL, &local.final);
	}
	if (ret == 0) {
		*stage = "REPORT RX";
		ret = twr_receive(radio, TWR_REPORT, peer, self, true, exchange,
				  TWR_PEER_TIMEOUT_MS, &message, &report_rx);
	}
	if (ret == 0) {
		*stage = "ToF calculation";
		ret = twr_distance_mm(&local, &message.remote, distance_mm);
	}
	return ret;
}

/**
 * @brief Wait for the next acquisition slot without accumulating phase drift.
 * @param[in,out] next_start_us Absolute scheduled start time in microseconds.
 * @param[in,out] overruns Cumulative number of missed acquisition deadlines.
 * @note After an overrun, allow the responder to re-arm before starting again.
 *       Do not launch back-to-back catch-up exchanges.
 */
static void wait_next_exchange(uint64_t *next_start_us, uint32_t *overruns)
{
	const uint64_t now_us = k_ticks_to_us_floor64((uint64_t)k_uptime_ticks());

	*next_start_us += TWR_INTERVAL_US;
	if (*next_start_us <= now_us) {
		++(*overruns); /* Deliberate unsigned wrap of diagnostic counter. */
		*next_start_us = now_us + ((uint64_t)TWR_TURNAROUND_MS * 1000U);
	}
	(void)k_sleep(K_TIMEOUT_ABS_US(*next_start_us));
}

/**
 * @brief Acquire at a target 60 Hz and publish every valid range via RTT.
 * @return Zero only if the application has stopped after an unrecoverable fault.
 */
int main(void)
{
	uint32_t exchange = sys_rand32_get();
	uint32_t distance_mm;
	uint32_t previous_ms;
	uint32_t overruns = 0U;
	uint64_t next_start_us;
	const char *stage = "startup";
	int ret;

	printk("Glaz BIG UWB initiator (UWB only; target 60 Hz, raw distances)\n");
	ret = twr_radio_start(radio);
	next_start_us = k_ticks_to_us_floor64((uint64_t)k_uptime_ticks());
	previous_ms = (uint32_t)(next_start_us / 1000U);
	while (ret == 0) {
		ret = range_once(exchange, &distance_mm, &stage);
		if (ret == 0) {
			const uint32_t now_ms = k_uptime_get_32();
			/* Unsigned subtraction tolerates uptime counter wrap. */
			const uint32_t elapsed_ms = now_ms - previous_ms;
			struct dw3110_info info = {0};
			const int info_ret = dw3110_get_info(radio, &info);

			previous_ms = now_ms;
			printk("TWR %08x: distance=%u.%03u m (%u mm) "
			       "elapsed=%u ms overruns=%u irq=%u info=%d\n",
			       (unsigned int)exchange, (unsigned int)(distance_mm / 1000U),
			       (unsigned int)(distance_mm % 1000U), (unsigned int)distance_mm,
			       (unsigned int)elapsed_ms, (unsigned int)overruns,
			       (unsigned int)info.irq_count, info_ret);
		} else {
			printk("TWR %08x: no valid range\n", (unsigned int)exchange);
			ret = twr_recover(radio, stage, ret);
			previous_ms = k_uptime_get_32();
		}
		++exchange; /* Deliberate unsigned wrap; no overlapping exchanges. */
		if (ret == 0) {
			wait_next_exchange(&next_start_us, &overruns);
		}
	}
	printk("UWB initiator stopped: %d; reset to retry\n", ret);
	return 0;
}
