/*
 * Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
 * SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
 */

/**
 * @file
 * @brief Portable wire format and asymmetric double-sided UWB ranging math.
 * @defgroup glaz_twr Glaz example TWR protocol
 * @{
 */
#ifndef GLAZ_EXAMPLES_UWB_TWR_H_
#define GLAZ_EXAMPLES_UWB_TWR_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** Native DW3110 timestamp mask (40 bits). */
#define TWR_TIMESTAMP_MASK UINT64_C(0xffffffffff)
/** MAC header plus versioned Glaz protocol header, excluding FCS. */
#define TWR_HEADER_SIZE 17U
/** REPORT adds three five-byte timestamps. */
#define TWR_REPORT_SIZE 32U
/** Maximum encoded length, excluding FCS. */
#define TWR_FRAME_SIZE TWR_REPORT_SIZE
/** Maximum permitted interval between related timestamps: 100 ms. */
#define TWR_MAX_INTERVAL_DTU UINT64_C(6389760000)
/** Upper plausibility bound for the example, not a radio-range guarantee. */
#define TWR_MAX_DISTANCE_MM 200000U
/** Number of valid ranges in each non-overlapping arithmetic mean. */
#define TWR_AVERAGE_SAMPLES 10U

/** @brief Fixed-memory accumulator for a batch of valid ranges. */
struct twr_average {
	uint32_t sum_mm; /**< Sum of the current batch in millimetres. */
	uint32_t count;  /**< Number of accepted ranges in the current batch. */
};

/** @brief Frame identifiers for a four-frame exchange. */
enum twr_type {
	TWR_POLL = 1,     /**< Initiator starts the exchange. */
	TWR_RESPONSE = 2, /**< Responder replies. */
	TWR_FINAL = 3,    /**< Initiator sends its second timing marker. */
	TWR_REPORT = 4,   /**< Responder returns three observed timestamps. */
};

/** @brief Timestamps on one device; meanings depend on its role. */
struct twr_triplet {
	uint64_t poll;     /**< Initiator TX / responder RX of POLL. */
	uint64_t response; /**< Initiator RX / responder TX of RESPONSE. */
	uint64_t final;    /**< Initiator TX / responder RX of FINAL. */
};

/** @brief Decoded protocol message; no packed-structure casts are used. */
struct twr_message {
	enum twr_type type;          /**< Frame type. */
	uint16_t pan;               /**< Example PAN identifier. */
	uint16_t source;            /**< Short address of the transmitter. */
	uint16_t destination;       /**< Short address of the intended receiver. */
	uint32_t exchange;          /**< Exchange identifier, common to all four frames. */
	struct twr_triplet remote;  /**< REPORT timestamps, zero in other frames. */
};

/**
 * @brief Serialize a frame using explicit little-endian fields.
 * @param message Message to serialize.
 * @param[out] frame Caller-owned buffer; FCS is not included.
 * @param capacity Available buffer bytes.
 * @param[out] length Encoded byte count, zero on failure.
 * @return 0, -EINVAL, -EMSGSIZE, or -ERANGE.
 */
int twr_encode(const struct twr_message *message, uint8_t *frame,
	       size_t capacity, size_t *length);

/**
 * @brief Validate and decode an exact-length frame.
 * @param frame Bytes received after hardware FCS validation.
 * @param length Received byte count excluding FCS.
 * @param[out] message Output, modified only on success.
 * @return 0 or a negative errno for malformed or unsupported frames.
 */
int twr_decode(const uint8_t *frame, size_t length, struct twr_message *message);

/**
 * @brief Check the peer, frame type, PAN and optional active exchange ID.
 * @param message Decoded message (must have passed twr_decode()).
 * @param type Expected message type.
 * @param pan Expected PAN.
 * @param source Expected source short address.
 * @param destination Expected destination short address.
 * @param match_exchange Require the given ID if true.
 * @param exchange Expected exchange ID.
 * @return True only when the message belongs to the expected peer and phase.
 */
bool twr_matches(const struct twr_message *message, enum twr_type type, uint16_t pan,
		 uint16_t source, uint16_t destination, bool match_exchange, uint32_t exchange);


/**
 * @brief Calculate distance using six actual timestamps, independent of host timing.
 * @param initiator POLL TX, RESPONSE RX, FINAL TX, all on the initiator clock.
 * @param responder POLL RX, RESPONSE TX, FINAL RX, all on the responder clock.
 * @param[out] distance_mm Rounded nonnegative range on success only.
 * @return 0, -EINVAL for bad input, or -ERANGE for implausible intervals/ToF.
 * @note Valid intervals must be short relative to the 40-bit clock wrap period.
 */
int twr_distance_mm(const struct twr_triplet *initiator,
		    const struct twr_triplet *responder, uint32_t *distance_mm);

/**
 * @brief Add one valid distance to a non-overlapping ten-sample mean.
 * @param[in,out] average Zero-initialized accumulator; reset after each mean.
 * @param sample_mm Valid distance in millimetres.
 * @param[out] mean_mm Rounded arithmetic mean, written only on completion.
 * @return True when exactly ten samples have been accumulated; false otherwise.
 * @note Invalid input leaves the accumulator unchanged. The caller must reset
 *       the accumulator when a failed exchange invalidates a partial batch.
 */
bool twr_average_add(struct twr_average *average, uint32_t sample_mm, uint32_t *mean_mm);

/** @} */
#endif /* GLAZ_EXAMPLES_UWB_TWR_H_ */
