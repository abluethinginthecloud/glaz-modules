/*
 * Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
 * SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
 */

/** @file
 * @brief Glaz BIG UWB responder: return three actual local timestamps.
 */
#include <errno.h>
#include <stdint.h>
#include <glaz/drivers/dw3110.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include "twr_radio.h"

/** Device described by the BIG board, with no hard-coded SPI/GPIO pins. */
static const struct device *const radio = DEVICE_DT_GET(DT_NODELABEL(dw3110));

/**
 * @brief Wait for a POLL, complete the corresponding RESPONSE/FINAL/REPORT.
 * @param[out] stage Last operation, for diagnostics; NULL for normal idle timeout.
 * @param[in,out] report_count Successful reports since the last RTT summary.
 * @return 0 for a completed exchange or normal idle; negative errno otherwise.
 */
static int respond_once(const char **stage, uint32_t *report_count)
{
	const uint16_t self = (uint16_t)CONFIG_GLAZ_UWB_RESPONDER_ID;
	const uint16_t peer = (uint16_t)CONFIG_GLAZ_UWB_INITIATOR_ID;
	struct twr_triplet local;
	struct twr_message poll;
	struct twr_message final;
	uint64_t report_tx;
	int ret;

	*stage = "POLL RX";
	ret = twr_receive(radio, TWR_POLL, peer, self, false, 0U,
			  TWR_LISTEN_MS, &poll, &local.poll);
	if (ret == -ETIMEDOUT) {
		/* Normal listening state: no peer, no false error or RTT spam. */
		*stage = NULL;
		*report_count = 0U;
		return 0;
	}
	if (ret == 0) {
		k_msleep(TWR_TURNAROUND_MS);
		*stage = "RESPONSE TX";
		ret = twr_send(radio, TWR_RESPONSE, self, peer, poll.exchange, NULL,
			       &local.response);
	}
	if (ret == 0) {
		*stage = "FINAL RX";
		ret = twr_receive(radio, TWR_FINAL, peer, self, true, poll.exchange,
				  TWR_PEER_TIMEOUT_MS, &final, &local.final);
	}
	if (ret == 0) {
		k_msleep(TWR_TURNAROUND_MS);
		*stage = "REPORT TX";
		ret = twr_send(radio, TWR_REPORT, self, peer, poll.exchange, &local, &report_tx);
	}
	if (ret == 0) {
		++(*report_count);
		if (*report_count == TWR_AVERAGE_SAMPLES) {
			struct dw3110_info info = {0};
			const int info_ret = dw3110_get_info(radio, &info);

			printk("TWR %08x: %u timestamp reports sent irq=%u info=%d\n",
			       (unsigned int)poll.exchange, (unsigned int)*report_count,
			       (unsigned int)info.irq_count, info_ret);
			*report_count = 0U;
		}
	}
	return ret;
}

/**
 * @brief Initialize the responder and accept independent TWR exchanges.
 * @return Zero after an unrecoverable error stops the application.
 */
int main(void)
{
	const char *stage = "startup";
	uint32_t report_count = 0U;
	int ret;

	printk("Glaz BIG UWB responder (UWB only)\n");
	ret = twr_radio_start(radio);
	if (ret == 0) {
		printk("Listening for UWB POLL frames\n");
	}
	while (ret == 0) {
		ret = respond_once(&stage, &report_count);
		if (ret != 0) {
			report_count = 0U;
			ret = twr_recover(radio, stage, ret);
			k_msleep(10);
		}
	}
	printk("UWB responder stopped: %d; reset to retry\n", ret);
	return 0;
}
