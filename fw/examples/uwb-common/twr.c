/*
 * Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
 * SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
 */

/** @file
 * @brief Portable, checked serialization and asymmetric double-sided TWR.
 */
#include "twr.h"

#include <errno.h>
#include <float.h>
#include <stdbool.h>

/** Data frame, PAN compression, short addresses, no ACK/security. */
#define TWR_FCF UINT16_C(0x8841)
/** Example protocol signature, not a standardized MAC protocol. */
#define TWR_MAGIC_0 UINT8_C(0x47)
/** Second signature byte. */
#define TWR_MAGIC_1 UINT8_C(0x55)
/** Wire format version. */
#define TWR_VERSION UINT8_C(1)
/** DW3110 timestamp frequency in Hz (499.2 MHz x 128). */
#define TWR_DTU_HZ 63897600000.0
/** Approximate speed of light in air (m/s). */
#define TWR_C_AIR 299702547.0

_Static_assert(DBL_MANT_DIG >= 53, "TWR cancellation requires binary64 precision");
_Static_assert(TWR_AVERAGE_SAMPLES <=
	       (UINT32_MAX - TWR_AVERAGE_SAMPLES / 2U) / TWR_MAX_DISTANCE_MM,
	       "TWR average accumulator must not overflow");

/**
 * @brief Store a fixed-width unsigned little-endian integer.
 * @param[out] out Buffer of at least count bytes.
 * @param value Unsigned integer.
 * @param count Byte count (2, 4 or 5 in this protocol).
 */
static void put_le(uint8_t *out, uint64_t value, size_t count)
{
	for (size_t i = 0U; i < count; ++i) {
		out[i] = (uint8_t)(value & UINT64_C(0xff));
		value >>= 8U;
	}
}

/**
 * @brief Decode a fixed-width unsigned little-endian integer.
 * @param in Buffer of at least count bytes.
 * @param count Byte count (2, 4 or 5 in this protocol).
 * @return Decoded integer.
 */
static uint64_t get_le(const uint8_t *in, size_t count)
{
	uint64_t value = 0U;

	for (size_t i = 0U; i < count; ++i) {
		value |= (uint64_t)in[i] << (8U * i);
	}
	return value;
}

/**
 * @brief Check timestamps before encoding or modular arithmetic.
 * @param ts Timestamp triplet.
 * @return True when all timestamps fit in the hardware counter.
 */
static bool valid_timestamps(const struct twr_triplet *ts)
{
	return (ts->poll <= TWR_TIMESTAMP_MASK) &&
	       (ts->response <= TWR_TIMESTAMP_MASK) && (ts->final <= TWR_TIMESTAMP_MASK);
}

/**
 * @brief Validate unicast endpoints and a non-broadcast PAN.
 * @param message Message containing addressing fields.
 * @return True when addresses are distinct and legal for this example.
 */
static bool valid_addresses(const struct twr_message *message)
{
	return (message->source != message->destination) &&
	       (message->source < UINT16_C(0xfffe)) &&
	       (message->destination < UINT16_C(0xfffe)) && (message->pan != UINT16_MAX);
}

/**
 * @brief Determine the only valid encoded length for a given frame type.
 * @param type Protocol frame type.
 * @return Header or report length; zero for unknown types.
 */
static size_t wire_length(enum twr_type type)
{
	switch (type) {
	case TWR_POLL:
	case TWR_RESPONSE:
	case TWR_FINAL:
		return TWR_HEADER_SIZE;
	case TWR_REPORT:
		return TWR_REPORT_SIZE;
	default:
		return 0U;
	}
}

int twr_encode(const struct twr_message *message, uint8_t *frame,
	       size_t capacity, size_t *length)
{
	size_t required;

	if (length != NULL) {
		*length = 0U;
	}
	if ((message == NULL) || (frame == NULL) || (length == NULL)) {
		return -EINVAL;
	}
	required = wire_length(message->type);
	if ((required == 0U) || !valid_addresses(message)) {
		return -EINVAL;
	}
	if (capacity < required) {
		return -EMSGSIZE;
	}
	if ((message->type == TWR_REPORT) && !valid_timestamps(&message->remote)) {
		return -ERANGE;
	}

	put_le(&frame[0], TWR_FCF, 2U);
	frame[2] = (uint8_t)(message->exchange & UINT32_C(0xff));
	put_le(&frame[3], message->pan, 2U);
	put_le(&frame[5], message->destination, 2U);
	put_le(&frame[7], message->source, 2U);
	frame[9] = TWR_MAGIC_0;
	frame[10] = TWR_MAGIC_1;
	frame[11] = TWR_VERSION;
	frame[12] = (uint8_t)message->type;
	put_le(&frame[13], message->exchange, 4U);
	if (message->type == TWR_REPORT) {
		put_le(&frame[17], message->remote.poll, 5U);
		put_le(&frame[22], message->remote.response, 5U);
		put_le(&frame[27], message->remote.final, 5U);
	}
	*length = required;
	return 0;
}

int twr_decode(const uint8_t *frame, size_t length, struct twr_message *message)
{
	struct twr_message decoded = {0};

	if ((frame == NULL) || (message == NULL)) {
		return -EINVAL;
	}
	if ((length < TWR_HEADER_SIZE) || (length > TWR_FRAME_SIZE)) {
		return -EMSGSIZE;
	}
	if ((get_le(&frame[0], 2U) != TWR_FCF) || (frame[9] != TWR_MAGIC_0) ||
	    (frame[10] != TWR_MAGIC_1) || (frame[11] != TWR_VERSION) ||
	    (frame[12] < (uint8_t)TWR_POLL) || (frame[12] > (uint8_t)TWR_REPORT)) {
		return -EBADMSG;
	}
	decoded.type = (enum twr_type)frame[12];
	if (length != wire_length(decoded.type)) {
		return -EMSGSIZE;
	}
	decoded.pan = (uint16_t)get_le(&frame[3], 2U);
	decoded.destination = (uint16_t)get_le(&frame[5], 2U);
	decoded.source = (uint16_t)get_le(&frame[7], 2U);
	decoded.exchange = (uint32_t)get_le(&frame[13], 4U);
	if (!valid_addresses(&decoded) ||
	    (frame[2] != (uint8_t)(decoded.exchange & UINT32_C(0xff)))) {
		return -EBADMSG;
	}
	if (decoded.type == TWR_REPORT) {
		decoded.remote.poll = get_le(&frame[17], 5U);
		decoded.remote.response = get_le(&frame[22], 5U);
		decoded.remote.final = get_le(&frame[27], 5U);
	}
	*message = decoded;
	return 0;
}

bool twr_matches(const struct twr_message *message, enum twr_type type, uint16_t pan,
		 uint16_t source, uint16_t destination, bool match_exchange, uint32_t exchange)
{
	return (message != NULL) && (message->type == type) && (message->pan == pan) &&
	       (message->source == source) && (message->destination == destination) &&
	       (!match_exchange || (message->exchange == exchange));
}

/**
 * @brief Calculate a forward interval across a possible 40-bit counter wrap.
 * @param later Later timestamp on the same clock.
 * @param earlier Earlier timestamp on the same clock.
 * @return Modular elapsed device time units.
 */
static uint64_t elapsed(uint64_t later, uint64_t earlier)
{
	return (later - earlier) & TWR_TIMESTAMP_MASK;
}

/**
 * @brief Reject zero, excessively delayed or out-of-order modular intervals.
 * @param interval Interval in device time units.
 * @return True when inside the sample's deadline envelope.
 */
static bool valid_interval(uint64_t interval)
{
	return (interval > 0U) && (interval <= TWR_MAX_INTERVAL_DTU);
}

int twr_distance_mm(const struct twr_triplet *initiator,
		    const struct twr_triplet *responder, uint32_t *distance_mm)
{
	uint64_t ra;
	uint64_t da;
	uint64_t rb;
	uint64_t db;
	double numerator;
	double denominator;
	double mm;

	if ((initiator == NULL) || (responder == NULL) || (distance_mm == NULL) ||
	    !valid_timestamps(initiator) || !valid_timestamps(responder)) {
		return -EINVAL;
	}
	ra = elapsed(initiator->response, initiator->poll);
	da = elapsed(initiator->final, initiator->response);
	db = elapsed(responder->response, responder->poll);
	rb = elapsed(responder->final, responder->response);
	if (!valid_interval(ra) || !valid_interval(da) ||
	    !valid_interval(rb) || !valid_interval(db)) {
		return -ERANGE;
	}

	/* Convert before multiplying: valid uint64_t products can overflow.
	 * The bounded, asymmetric DS-TWR equation cancels first-order clock skew.
	 */
	numerator = ((double)ra * (double)rb) - ((double)da * (double)db);
	denominator = (double)ra + (double)rb + (double)da + (double)db;
	mm = (numerator / denominator) * (TWR_C_AIR * 1000.0 / TWR_DTU_HZ);
	/* Reject negative/NaN/out-of-envelope values, never clamp bad ranges. */
	if (!(mm >= 0.0) || !(mm <= (double)TWR_MAX_DISTANCE_MM)) {
		return -ERANGE;
	}
	*distance_mm = (uint32_t)(mm + 0.5);
	return 0;
}

bool twr_average_add(struct twr_average *average, uint32_t sample_mm, uint32_t *mean_mm)
{
	if ((average == NULL) || (mean_mm == NULL) || (sample_mm > TWR_MAX_DISTANCE_MM)) {
		return false;
	}

	average->sum_mm += sample_mm;
	++average->count;
	if (average->count < TWR_AVERAGE_SAMPLES) {
		return false;
	}

	/* Round the arithmetic mean to the nearest millimetre. */
	*mean_mm = (average->sum_mm + TWR_AVERAGE_SAMPLES / 2U) / TWR_AVERAGE_SAMPLES;
	*average = (struct twr_average){0};
	return true;
}
