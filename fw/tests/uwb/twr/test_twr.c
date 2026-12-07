/*
 * Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
 * SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
 */

/** @file
 * @brief Host tests for the same serializer and ranging calculation used on the MCU.
 */
#include "twr.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

/** @brief Exercise all frame types, precise lengths, byte order and malformed data. */
static void test_wire(void)
{
	const struct twr_message original = {
		.type = TWR_REPORT,
		.pan = UINT16_C(0xb1a2),
		.source = 2U,
		.destination = 1U,
		.exchange = UINT32_C(0x12345678),
		.remote = {UINT64_C(0x123456789a), UINT64_C(0xabcdef0123), TWR_TIMESTAMP_MASK},
	};
	const uint8_t expected[] = {
		0x41, 0x88, 0x78, 0xa2, 0xb1, 0x01, 0x00, 0x02, 0x00,
		0x47, 0x55, 0x01, 0x04, 0x78, 0x56, 0x34, 0x12,
		0x9a, 0x78, 0x56, 0x34, 0x12, 0x23, 0x01, 0xef, 0xcd, 0xab,
		0xff, 0xff, 0xff, 0xff, 0xff,
	};
	uint8_t frame[TWR_FRAME_SIZE + 1U];
	struct twr_message decoded;
	struct twr_message message = original;
	size_t length = 0U;

	assert(twr_encode(&original, frame, sizeof(frame), &length) == 0);
	assert(length == sizeof(expected));
	assert(memcmp(frame, expected, length) == 0);
	assert(twr_decode(frame, length, &decoded) == 0);
	assert(decoded.type == original.type && decoded.pan == original.pan);
	assert(decoded.source == original.source && decoded.destination == original.destination);
	assert(decoded.exchange == original.exchange);
	assert(decoded.remote.poll == original.remote.poll);
	assert(decoded.remote.response == original.remote.response);
	assert(decoded.remote.final == original.remote.final);
	assert(twr_matches(&decoded, TWR_REPORT, original.pan, 2U, 1U, true, original.exchange));
	assert(!twr_matches(&decoded, TWR_FINAL, original.pan, 2U, 1U, true, original.exchange));
	assert(!twr_matches(&decoded, TWR_REPORT, 0U, 2U, 1U, true, original.exchange));
	assert(!twr_matches(&decoded, TWR_REPORT, original.pan, 1U, 1U, true, original.exchange));
	assert(!twr_matches(&decoded, TWR_REPORT, original.pan, 2U, 2U, true, original.exchange));
	assert(!twr_matches(&decoded, TWR_REPORT, original.pan, 2U, 1U, true, original.exchange + 1U));
	assert(twr_matches(&decoded, TWR_REPORT, original.pan, 2U, 1U, false, 0U));
	assert(!twr_matches(NULL, TWR_REPORT, original.pan, 2U, 1U, false, 0U));
	for (size_t i = 0U; i < length; ++i) {
		assert(twr_decode(frame, i, &decoded) != 0);
	}
	assert(twr_decode(frame, length + 1U, &decoded) != 0);
	for (size_t i = 0U; i < 3U; ++i) {
		const size_t index = 9U + i;
		frame[index] ^= 0x80U;
		assert(twr_decode(frame, length, &decoded) != 0);
		frame[index] ^= 0x80U;
	}
	frame[2] ^= 1U;
	assert(twr_decode(frame, length, &decoded) != 0);
	frame[2] ^= 1U;
	frame[12] = 0U;
	assert(twr_decode(frame, length, &decoded) != 0);
	assert(twr_encode(&original, frame, TWR_REPORT_SIZE - 1U, &length) == -EMSGSIZE);
	assert(length == 0U);
	message.source = message.destination;
	assert(twr_encode(&message, frame, sizeof(frame), &length) == -EINVAL);
	message = original;
	message.remote.final = TWR_TIMESTAMP_MASK + 1U;
	assert(twr_encode(&message, frame, sizeof(frame), &length) == -ERANGE);
	assert(twr_encode(NULL, frame, sizeof(frame), &length) == -EINVAL);
	assert(twr_decode(NULL, 0U, &decoded) == -EINVAL);
	for (unsigned int type = TWR_POLL; type <= TWR_FINAL; ++type) {
		message = original;
		message.type = (enum twr_type)type;
		assert(twr_encode(&message, frame, sizeof(frame), &length) == 0);
		assert(length == TWR_HEADER_SIZE);
		assert(twr_decode(frame, length, &decoded) == 0);
		assert(decoded.type == message.type);
		assert(decoded.remote.poll == 0U && decoded.remote.final == 0U);
	}
}

/** @brief Generate an independent 40-bit clock observation with ppm frequency error.
 * @param time Reference time in nominal device time units.
 * @param offset Clock phase offset.
 * @param scale Clock rate relative to nominal.
 * @return Rounded timestamp modulo 2^40.
 */
static uint64_t stamp(uint64_t time, uint64_t offset, double scale)
{
	return (offset + (uint64_t)(((double)time * scale) + 0.5)) & TWR_TIMESTAMP_MASK;
}

/** @brief Verify independent clocks, asymmetric turnarounds and counter wrap. */
static void test_math(void)
{
	/* Different host turnarounds, arbitrary clock offsets, both wrap. */
	const uint64_t db = UINT64_C(610000000);
	const uint64_t da = UINT64_C(920000000);
	const double mm_per_dtu = 299702547000.0 / 63897600000.0;
	const uint64_t times[] = {0U, 213U, 2132U, 21320U, 42000U};
	const double scales[] = {1.0, 0.99997, 1.00003};
	uint32_t mm;

	for (size_t i = 0U; i < sizeof(times) / sizeof(times[0]); ++i) {
		const uint64_t tof = times[i];
		const uint64_t t1 = 0U;
		const uint64_t t2 = t1 + tof;
		const uint64_t t3 = t2 + db;
		const uint64_t t4 = t3 + tof;
		const uint64_t t5 = t4 + da;
		const uint64_t t6 = t5 + tof;
		const uint32_t expected = (uint32_t)((double)tof * mm_per_dtu + 0.5);

		for (size_t a = 0U; a < sizeof(scales) / sizeof(scales[0]); ++a) {
			for (size_t b = 0U; b < sizeof(scales) / sizeof(scales[0]); ++b) {
				const struct twr_triplet initiator = {
					stamp(t1, TWR_TIMESTAMP_MASK - 300U, scales[a]),
					stamp(t4, TWR_TIMESTAMP_MASK - 300U, scales[a]),
					stamp(t5, TWR_TIMESTAMP_MASK - 300U, scales[a]),
				};
				const struct twr_triplet responder = {
					stamp(t2, TWR_TIMESTAMP_MASK - 400U, scales[b]),
					stamp(t3, TWR_TIMESTAMP_MASK - 400U, scales[b]),
					stamp(t6, TWR_TIMESTAMP_MASK - 400U, scales[b]),
				};

				/* Zero range can be rejected after timestamp quantization. */
				if (tof == 0U) {
					const int ret = twr_distance_mm(&initiator, &responder, &mm);

					assert((ret == -ERANGE) || ((ret == 0) && (mm <= 5U)));
				} else {
					assert(twr_distance_mm(&initiator, &responder, &mm) == 0);
					assert(mm + 12U >= expected && mm <= expected + 12U);
				}
			}
		}
	}
	{
		const struct twr_triplet a = {0U, 1000U, 2000U};
		struct twr_triplet b = {0U, 1200U, 2000U};

		mm = 123U;
		assert(twr_distance_mm(&a, &b, &mm) == -ERANGE);
		assert(mm == 123U);
		b.response = 0U;
		assert(twr_distance_mm(&a, &b, &mm) == -ERANGE);
		b.response = TWR_MAX_INTERVAL_DTU + 1U;
		assert(twr_distance_mm(&a, &b, &mm) == -ERANGE);
		b.response = TWR_TIMESTAMP_MASK + 1U;
		assert(twr_distance_mm(&a, &b, &mm) == -EINVAL);
		assert(twr_distance_mm(NULL, &b, &mm) == -EINVAL);
		assert(twr_distance_mm(&a, &b, NULL) == -EINVAL);
	}
	{
		/* Products above uint64_t range must not overflow integer arithmetic. */
		const uint64_t delay = UINT64_C(5000000000);
		const uint64_t tof = 2000U;
		const struct twr_triplet a = {0U, delay + 2U * tof, 2U * delay + 2U * tof};
		const struct twr_triplet b = {tof, delay + tof, 2U * delay + 3U * tof};

		assert(twr_distance_mm(&a, &b, &mm) == 0);
		assert(mm == (uint32_t)((double)tof * mm_per_dtu + 0.5));
	}
	{
		/* A mathematically valid but implausibly large sample is rejected. */
		const struct twr_triplet a = {0U, 1100000U, 2100000U};
		const struct twr_triplet b = {50000U, 1050000U, 2150000U};

		assert(twr_distance_mm(&a, &b, &mm) == -ERANGE);
	}
}

/** @brief Verify fixed-size arithmetic means, rounding, reset and maximum range. */
static void test_average(void)
{
	struct twr_average average = {0};
	uint32_t mean_mm = 123U;

	for (uint32_t i = 0U; i < TWR_AVERAGE_SAMPLES - 1U; ++i) {
		assert(!twr_average_add(&average, 1000U + i, &mean_mm));
		assert(mean_mm == 123U);
	}
	assert(!twr_average_add(&average, TWR_MAX_DISTANCE_MM + 1U, &mean_mm));
	assert(average.count == TWR_AVERAGE_SAMPLES - 1U);
	assert(twr_average_add(&average, 1009U, &mean_mm));
	assert(mean_mm == 1005U);
	assert((average.count == 0U) && (average.sum_mm == 0U));

	/* Simulate a failed exchange discarding an incomplete batch. */
	assert(!twr_average_add(&average, 1U, &mean_mm));
	average = (struct twr_average){0};
	for (uint32_t i = 0U; i < TWR_AVERAGE_SAMPLES; ++i) {
		const bool ready = twr_average_add(&average, TWR_MAX_DISTANCE_MM, &mean_mm);

		assert(ready == (i == TWR_AVERAGE_SAMPLES - 1U));
	}
	assert(mean_mm == TWR_MAX_DISTANCE_MM);
	assert((average.count == 0U) && (average.sum_mm == 0U));
	assert(!twr_average_add(NULL, 1U, &mean_mm));
	assert(!twr_average_add(&average, 1U, NULL));

	/* One million consecutive samples: no accumulation across batches. */
	for (uint32_t i = 0U; i < 1000000U; ++i) {
		const bool ready = twr_average_add(&average, 1234U, &mean_mm);

		assert(ready == ((i % TWR_AVERAGE_SAMPLES) == TWR_AVERAGE_SAMPLES - 1U));
		if (ready) {
			assert(mean_mm == 1234U);
		}
	}
	assert((average.count == 0U) && (average.sum_mm == 0U));
}

/** @brief Run the portable unit tests. @return 0 when all assertions pass. */
int main(void)
{
	test_wire();
	test_math();
	test_average();
	(void)puts("PASS: TWR wire, clocks, wrap, ToF bounds and 1000000-sample averaging");
	return 0;
}
