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

/** Idle time between exchanges, also gives the responder time to recover. */
#define TWR_INTERVAL_MS 500U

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
 * @brief Initialize the radio and publish a fresh range to SEGGER RTT.
 * @return Zero only if the application has stopped after an unrecoverable fault.
 */
int main(void)
{
	uint32_t exchange = sys_rand32_get();
	uint32_t distance_mm;
	struct dw3110_info info;
	const char *stage = "startup";
	int ret;

	printk("Glaz BIG UWB initiator (UWB only)\n");
	ret = twr_radio_start(radio);
	while (ret == 0) {
		ret = range_once(exchange, &distance_mm, &stage);
		if (ret == 0) {
			printk("TWR %08x: distance=%u.%03u m (%u mm)",
			       (unsigned int)exchange, (unsigned int)(distance_mm / 1000U),
			       (unsigned int)(distance_mm % 1000U), (unsigned int)distance_mm);
			if (dw3110_get_info(radio, &info) == 0) {
				printk(" irq=%u", (unsigned int)info.irq_count);
			}
			printk("\n");
		} else {
			printk("TWR %08x: no valid range\n", (unsigned int)exchange);
			ret = twr_recover(radio, stage, ret);
		}
		++exchange; /* Deliberate unsigned wrap; no overlapping exchanges. */
		k_msleep(TWR_INTERVAL_MS);
	}
	printk("UWB initiator stopped: %d; reset to retry\n", ret);
	return 0;
}
