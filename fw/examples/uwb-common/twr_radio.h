/*
 * Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
 * SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
 */

/** @file
 * @brief Common Zephyr radio configuration and bounded frame exchange helpers.
 */
#ifndef GLAZ_EXAMPLES_UWB_TWR_RADIO_H_
#define GLAZ_EXAMPLES_UWB_TWR_RADIO_H_

#include "twr.h"
#include <stdbool.h>
#include <zephyr/device.h>

/** Time for the peer to finish SPI readout and re-enable its receiver. */
#define TWR_TURNAROUND_MS 10U
/** Bound on waiting for a peer frame in an active exchange. */
#define TWR_PEER_TIMEOUT_MS 80U
/** Idle responder listen window; it restarts listening on timeout. */
#define TWR_LISTEN_MS 500U
/** @brief Configure the common radio profile, retrying bounded initialization.
 * @param dev DW3110 device.
 * @return 0 or a negative errno.
 */
int twr_radio_start(const struct device *dev);

/**
 * @brief Send one message and obtain its actual hardware timestamp.
 * @param dev Configured DW3110 device.
 * @param type Frame type.
 * @param source Source short address.
 * @param destination Destination short address.
 * @param exchange Exchange ID.
 * @param report REPORT triplet, NULL for other frame types.
 * @param[out] timestamp Actual TX timestamp.
 * @return 0 or negative errno.
 */
int twr_send(const struct device *dev, enum twr_type type, uint16_t source,
	     uint16_t destination, uint32_t exchange, const struct twr_triplet *report,
	     uint64_t *timestamp);

/**
 * @brief Receive the expected frame within one absolute software deadline.
 * @param dev Configured DW3110 device.
 * @param type Expected frame type.
 * @param source Expected source address.
 * @param destination Expected destination address.
 * @param match_exchange Require the given ID if true; false for initial POLL.
 * @param exchange Expected ID when match_exchange is true.
 * @param timeout_ms Overall receive deadline.
 * @param[out] message Decoded, matching message.
 * @param[out] timestamp Actual RX timestamp for that message.
 * @return 0, -ETIMEDOUT or negative radio error. Unrelated frames are discarded.
 */
int twr_receive(const struct device *dev, enum twr_type type, uint16_t source,
		uint16_t destination, bool match_exchange, uint32_t exchange,
		uint32_t timeout_ms, struct twr_message *message, uint64_t *timestamp);

/**
 * @brief Print a failure and recover only when the driver reports a radio fault.
 * @param dev DW3110 device.
 * @param stage Short name of failed exchange phase.
 * @param error Operation result.
 * @return 0 when it is safe to attempt a new exchange; otherwise negative errno.
 */
int twr_recover(const struct device *dev, const char *stage, int error);

#endif /* GLAZ_EXAMPLES_UWB_TWR_RADIO_H_ */
