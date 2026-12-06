/*
 * Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
 * SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
 */

/** @file
 * @brief Shared Zephyr-side TWR radio configuration and checked frame exchange.
 */
#include "twr_radio.h"

#include <errno.h>
#include <glaz/drivers/dw3110.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/util.h>

/** Maximum time for one transmit including the long preamble. */
#define TWR_TX_TIMEOUT_MS 30U
/** Number of complete reset/configure attempts per recovery. */
#define TWR_INIT_ATTEMPTS 3U

BUILD_ASSERT(CONFIG_GLAZ_UWB_INITIATOR_ID != CONFIG_GLAZ_UWB_RESPONDER_ID,
	     "The peers must have different short addresses");
BUILD_ASSERT(TWR_FRAME_SIZE <= DW3110_MAX_FRAME_SIZE, "UWB frame exceeds standard PHR");
BUILD_ASSERT(TWR_LISTEN_MS <= DW3110_MAX_TIMEOUT_MS, "Listen timeout exceeds driver bound");

/**
 * @brief Long-preamble profile shared by both roles.
 * @details Reference TX RF settings are not measured emission limits.
 * The antenna-delay seeds must be calibrated on the assembled modules.
 */
static const struct dw3110_radio_config radio_config = {
	.profile = DW3110_PHY_1024_850K,
	.channel = 5U,
	.tx_antenna_delay = (uint16_t)CONFIG_GLAZ_UWB_TX_ANTENNA_DELAY,
	.rx_antenna_delay = (uint16_t)CONFIG_GLAZ_UWB_RX_ANTENNA_DELAY,
	.pg_delay = UINT8_C(0x34),
	.tx_power = UINT32_C(0xfdfdfdfd),
};

int twr_radio_start(const struct device *dev)
{
	struct dw3110_info info;
	int ret = -ENODEV;

	if (!device_is_ready(dev)) {
		printk("UWB device is not ready\n");
		return ret;
	}
	for (unsigned int attempt = 0U; attempt < TWR_INIT_ATTEMPTS; ++attempt) {
		ret = dw3110_configure(dev, &radio_config);
		if (ret == 0) {
			ret = dw3110_get_info(dev, &info);
			if (ret == 0) {
				printk("UWB ready: ID=0x%08x CH=5 850 kbit/s PLEN=1024 STS=off\n",
				       (unsigned int)info.device_id);
				printk("Antenna delay TX=%u RX=%u DTU (calibration required)\n",
				       (unsigned int)radio_config.tx_antenna_delay,
				       (unsigned int)radio_config.rx_antenna_delay);
				return 0;
			}
		}
		printk("UWB configure attempt %u failed: %d\n", attempt + 1U, ret);
		k_msleep(100);
	}
	return ret;
}

int twr_send(const struct device *dev, enum twr_type type, uint16_t source,
	     uint16_t destination, uint32_t exchange, const struct twr_triplet *report,
	     uint64_t *timestamp)
{
	struct twr_message message = {
		.type = type,
		.pan = (uint16_t)CONFIG_GLAZ_UWB_PAN_ID,
		.source = source,
		.destination = destination,
		.exchange = exchange,
	};
	uint8_t frame[TWR_FRAME_SIZE];
	size_t length;
	int ret;

	if (type == TWR_REPORT) {
		if (report == NULL) {
			return -EINVAL;
		}
		message.remote = *report;
	}
	ret = twr_encode(&message, frame, sizeof(frame), &length);
	if (ret == 0) {
		ret = dw3110_tx(dev, frame, length, TWR_TX_TIMEOUT_MS, timestamp);
	}
	return ret;
}

int twr_receive(const struct device *dev, enum twr_type type, uint16_t source,
		uint16_t destination, bool match_exchange, uint32_t exchange,
		uint32_t timeout_ms, struct twr_message *message, uint64_t *timestamp)
{
	const int64_t deadline = k_uptime_get() + (int64_t)timeout_ms;
	uint8_t frame[TWR_FRAME_SIZE];
	struct twr_message decoded;
	uint64_t received_at;
	size_t length;
	int64_t remaining;
	int ret;

	if ((message == NULL) || (timestamp == NULL) || (timeout_ms == 0U) ||
	    (timeout_ms > DW3110_MAX_TIMEOUT_MS)) {
		return -EINVAL;
	}
	for (;;) {
		remaining = deadline - k_uptime_get();
		if (remaining <= 0) {
			return -ETIMEDOUT;
		}
		ret = dw3110_rx(dev, frame, sizeof(frame), &length,
				 (uint32_t)remaining, &received_at);
		if ((ret == -EBADMSG) || (ret == -EMSGSIZE)) {
			continue;
		}
		if (ret != 0) {
			return ret;
		}
		ret = twr_decode(frame, length, &decoded);
		if ((ret == 0) && twr_matches(&decoded, type, (uint16_t)CONFIG_GLAZ_UWB_PAN_ID,
					      source, destination, match_exchange, exchange)) {
			*message = decoded;
			*timestamp = received_at;
			return 0;
		}
		/* Unrelated or malformed frame: re-arm within the same deadline. */
	}
}

int twr_recover(const struct device *dev, const char *stage, int error)
{
	struct dw3110_info info;
	int ret = dw3110_get_info(dev, &info);

	if (ret != 0) {
		printk("UWB %s error=%d diagnostic error=%d\n", stage, error, ret);
		return ret;
	}
	printk("UWB %s error=%d status=0x%08x irq=%u\n", stage, error,
	       (unsigned int)info.last_status, (unsigned int)info.irq_count);
	return info.configured ? 0 : twr_radio_start(dev);
}
