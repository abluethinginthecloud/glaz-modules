/*
 * Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
 * SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
 */

/**
 * @file main.c
 * @brief Read-only DW3110 SPI and reset smoke test for Glaz BIG Rev B.
 */

#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/printk.h>

#define UWB_NODE DT_NODELABEL(dw3110)
#define DW3110_DEVICE_ID UINT32_C(0xDECA0302)
#define DW3110_INIT_SPI_HZ UINT32_C(2000000)
#define READ_COUNT 5U

static struct spi_dt_spec uwb_spi =
	SPI_DT_SPEC_GET(UWB_NODE, SPI_WORD_SET(8) | SPI_TRANSFER_MSB, 0);
static const struct gpio_dt_spec uwb_reset =
	GPIO_DT_SPEC_GET(UWB_NODE, reset_gpios);
static const struct gpio_dt_spec uwb_irq =
	GPIO_DT_SPEC_GET(UWB_NODE, irq_gpios);

/**
 * @brief Assert DW3110 reset and release it without driving high.
 * @return 0 on success or a negative GPIO error.
 */
static int reset_transceiver(void)
{
	int ret;

	ret = gpio_pin_configure_dt(&uwb_reset,
				    GPIO_OUTPUT_ACTIVE | GPIO_OPEN_DRAIN);
	if (ret != 0) {
		return ret;
	}

	k_msleep(10);
	ret = gpio_pin_configure_dt(&uwb_reset, GPIO_INPUT);
	if (ret != 0) {
		return ret;
	}

	k_msleep(50);
	return 0;
}

/**
 * @brief Read the four-byte device identifier (register 0, offset 0).
 * @param[out] id Device identifier in host byte order.
 * @return 0 on success or a negative SPI error.
 *
 * The one-byte short read header is 0x00. Keep CS asserted for
 * the complete header and four-byte response. No radio TX is enabled.
 */
static int read_device_id(uint32_t *id)
{
	uint8_t tx[5] = {0U};
	uint8_t rx[5] = {0U};
	struct spi_buf tx_buf = {.buf = tx, .len = sizeof(tx)};
	struct spi_buf rx_buf = {.buf = rx, .len = sizeof(rx)};
	const struct spi_buf_set tx_set = {.buffers = &tx_buf, .count = 1U};
	const struct spi_buf_set rx_set = {.buffers = &rx_buf, .count = 1U};
	int ret;

	if (id == NULL) {
		return -EINVAL;
	}

	ret = spi_transceive_dt(&uwb_spi, &tx_set, &rx_set);
	if (ret == 0) {
		*id = sys_get_le32(&rx[1]);
	}

	return ret;
}

/**
 * @brief Check controller readiness, reset and read five consistent IDs.
 * @return 0 if all reads match DW3110; negative errno otherwise.
 */
int main(void)
{
	int ret;
	uint32_t id = 0U;

	/* The board maximum is 8 MHz. Keep the startup read at 2 MHz. */
	uwb_spi.config.frequency = DW3110_INIT_SPI_HZ;
	printk("Glaz BIG Rev B - DW3110 smoke test (SPIM30, 2 MHz)\n");
	if (!spi_is_ready_dt(&uwb_spi) ||
	    !gpio_is_ready_dt(&uwb_reset) ||
	    !gpio_is_ready_dt(&uwb_irq)) {
		printk("FAIL: SPI or GPIO device not ready\n");
		return -ENODEV;
	}

	ret = gpio_pin_configure_dt(&uwb_irq, GPIO_INPUT);
	if (ret != 0) {
		printk("FAIL: IRQ GPIO configuration: %d\n", ret);
		return ret;
	}

	ret = reset_transceiver();
	if (ret != 0) {
		printk("FAIL: reset: %d\n", ret);
		return ret;
	}

	for (uint32_t i = 0U; i < READ_COUNT; ++i) {
		ret = read_device_id(&id);
		if (ret != 0) {
			printk("FAIL: SPI transfer: %d\n", ret);
			return ret;
		}

		printk("DW3110 device ID: 0x%08" PRIX32 "\n", id);
		if (id != DW3110_DEVICE_ID) {
			printk("FAIL: unexpected device ID\n");
			return -EIO;
		}

		k_msleep(100);
	}

	printk("PASS: DW3110 device ID matched five times\n");
	return 0;
}
