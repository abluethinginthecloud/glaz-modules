/*
 * Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
 * SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
 */

/** @file Blink the Arduino carrier's green user LED at 1 Hz. */

#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>

static const struct gpio_dt_spec user_led = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);

/** Toggle D101 every half second, sleeping between transitions. */
int main(void)
{
	int error;

	if (!gpio_is_ready_dt(&user_led)) {
		return -ENODEV;
	}

	error = gpio_pin_configure_dt(&user_led, GPIO_OUTPUT_INACTIVE);
	while (error == 0) {
		error = gpio_pin_toggle_dt(&user_led);
		k_msleep(500);
	}

	return error;
}
