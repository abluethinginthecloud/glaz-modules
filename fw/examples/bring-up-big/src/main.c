/**
 * @file
 * @brief Glaz BIG bring-up: DW3110 identification, Wi-Fi scan and BLE.
 * @details Tests the three radio interfaces independently in one CPUAPP image.
 * @par Contact
 * j.longares@abluethinginthecloud.com
 * @par Website
 * https://abluethinginthecloud.com/
 * Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
 * SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
 */

#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/kernel.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/net_mgmt.h>
#include <zephyr/net/wifi_mgmt.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/util.h>

/** @brief Board-defined UWB SPI device. */
#define UWB_NODE DT_NODELABEL(dw3110)
/** @brief Expected DW3110 device identifier. */
#define DW3110_ID UINT32_C(0xDECA0302)
/** @brief Conservative SPI rate used for device identification. */
#define UWB_SPI_HZ UINT32_C(2000000)
/** @brief Number of consecutive identifier reads required. */
#define UWB_READ_COUNT 5U
/** @brief Delay between completed Wi-Fi scans, in seconds. */
#define WIFI_SCAN_INTERVAL_S 15
/** @brief Maximum wait for a scan completion, in seconds. */
#define WIFI_SCAN_TIMEOUT_S 30

BUILD_ASSERT(DT_NODE_HAS_STATUS(UWB_NODE, okay), "DW3110 must be enabled");
BUILD_ASSERT(DT_SAME_NODE(DT_BUS(UWB_NODE), DT_NODELABEL(spi30)),
             "DW3110 must use hardware SPIM30");
BUILD_ASSERT(DT_SAME_NODE(DT_BUS(DT_NODELABEL(nrf70)), DT_NODELABEL(spi00)),
             "nRF7002 must use hardware SPIM00");

/** @brief SPI mode 0, eight-bit words, MSB first. */
static struct spi_dt_spec uwb_spi =
    SPI_DT_SPEC_GET(UWB_NODE, SPI_WORD_SET(8) | SPI_TRANSFER_MSB);
/** @brief Active-low, bidirectional DW3110 reset line. */
static const struct gpio_dt_spec uwb_reset =
    GPIO_DT_SPEC_GET(UWB_NODE, reset_gpios);
/** @brief Active-high DW3110 interrupt line (input only in this demo). */
static const struct gpio_dt_spec uwb_irq =
    GPIO_DT_SPEC_GET(UWB_NODE, irq_gpios);

/** @brief BLE advertising state shared with connection callbacks. */
static atomic_t ble_enabled = ATOMIC_INIT(0);
/** @brief Connectable advertising, including the complete device name. */
static const struct bt_data advertising_data[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS, BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
    BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME,
            sizeof(CONFIG_BT_DEVICE_NAME) - 1U),
};

/** @brief Wi-Fi management event subscription. */
static struct net_mgmt_event_callback wifi_callback;
/** @brief Interface used for the Wi-Fi scan. Set once before registration. */
static struct net_if *wifi_iface;
/** @brief Number of access-point results in the current scan. */
static unsigned int wifi_count;
/** @brief Signals completion of the current asynchronous scan. */
static K_SEM_DEFINE(wifi_done, 0, 1);

/**
 * @brief Reset the DW3110 and release RSTn to high impedance.
 * @return Zero on success or a negative GPIO error.
 */
static int reset_uwb(void)
{
    int ret = gpio_pin_configure_dt(&uwb_reset,
                                    GPIO_OUTPUT_ACTIVE | GPIO_OPEN_DRAIN);

    if (ret == 0) {
        k_msleep(10);
        ret = gpio_pin_configure_dt(&uwb_reset, GPIO_INPUT);
        if (ret == 0) {
            k_msleep(50);
        }
    }

    return ret;
}

/**
 * @brief Read register zero, offset zero, using a single SPI transaction.
 * @param[out] id Device ID in host byte order.
 * @return Zero on success or a negative SPI error.
 * @note No UWB transmit command or OTP access is issued.
 */
static int read_uwb_id(uint32_t *id)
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

    /* Byte zero is the short read header. CS remains asserted for all bytes. */
    ret = spi_transceive_dt(&uwb_spi, &tx_set, &rx_set);
    if (ret == 0) {
        *id = sys_get_le32(&rx[1]);
    }

    return ret;
}

/**
 * @brief Test SPI/reset and identify the fitted UWB transceiver.
 * @return Zero if all five reads match DW3110, otherwise a negative error.
 */
static int identify_uwb(void)
{
    const struct device *const gpio2 = DEVICE_DT_GET(DT_NODELABEL(gpio2));
    int ret;
    uint32_t id = 0U;

    if (!spi_is_ready_dt(&uwb_spi) || !gpio_is_ready_dt(&uwb_reset) ||
        !gpio_is_ready_dt(&uwb_irq) || !device_is_ready(gpio2)) {
        return -ENODEV;
    }

    /* P2.06 is free on Rev B. Never drive it in this test, so a Rev A
     * development carrier with the documented MISO bridge can also be used.
     */
    ret = gpio_pin_configure(gpio2, 6U, GPIO_DISCONNECTED);
    if (ret != 0) {
        return ret;
    }

    uwb_spi.config.frequency = UWB_SPI_HZ;
    ret = gpio_pin_configure_dt(&uwb_irq, GPIO_INPUT);
    if (ret != 0) {
        return ret;
    }

    ret = reset_uwb();
    if (ret != 0) {
        return ret;
    }

    for (unsigned int i = 0U; i < UWB_READ_COUNT; ++i) {
        ret = read_uwb_id(&id);
        if (ret != 0) {
            return ret;
        }

        printk("UWB: read %u/%u: 0x%08" PRIX32 "\n",
               i + 1U, UWB_READ_COUNT, id);
        if (id != DW3110_ID) {
            printk("UWB: unexpected device ID (expected 0x%08" PRIX32 ")\n",
                   DW3110_ID);
            return -EIO;
        }

        k_msleep(100);
    }

    printk("UWB: PASS - Qorvo DW3110 detected (0x%08" PRIX32 ")\n", id);
    return 0;
}

/**
 * @brief Start connectable legacy advertising.
 * @return Zero on success or a negative Bluetooth error.
 */
static int start_advertising(void)
{
    int ret = bt_le_adv_start(BT_LE_ADV_CONN_FAST_1, advertising_data,
                              ARRAY_SIZE(advertising_data), NULL, 0U);

    if (ret == -EALREADY) {
        ret = 0;
    } else if (ret == 0) {
        printk("BLE: advertising (connectable): %s\n", CONFIG_BT_DEVICE_NAME);
    } else {
        /* The caller reports the failure. */
    }

    return ret;
}

/**
 * @brief Restart advertising outside the Bluetooth callback.
 * @param[in] work System work item.
 */
static void advertise_work_handler(struct k_work *work)
{
    ARG_UNUSED(work);

    if (atomic_get(&ble_enabled) != 0) {
        const int ret = start_advertising();

        if (ret != 0) {
            printk("BLE: advertising restart failed (%d)\n", ret);
        }
    }
}

/** @brief Defers restart until the connection object has been recycled. */
static K_WORK_DEFINE(advertise_work, advertise_work_handler);

/**
 * @brief Report a BLE connection attempt.
 * @param[in] conn Connection object, not retained.
 * @param[in] err HCI status, zero for success.
 */
static void connected(struct bt_conn *conn, uint8_t err)
{
    ARG_UNUSED(conn);

    if (err == 0U) {
        printk("BLE: client connected\n");
    } else {
        printk("BLE: connection failed (0x%02X)\n", (unsigned int)err);
    }
}

/**
 * @brief Report BLE disconnection.
 * @param[in] conn Connection object, not retained.
 * @param[in] reason HCI disconnection reason.
 */
static void disconnected(struct bt_conn *conn, uint8_t reason)
{
    ARG_UNUSED(conn);

    printk("BLE: client disconnected (reason 0x%02X)\n", (unsigned int)reason);
}

/** @brief Queue advertising after Zephyr releases the connection object. */
static void recycled(void)
{
    if (atomic_get(&ble_enabled) != 0) {
        const int ret = k_work_submit(&advertise_work);

        if (ret < 0) {
            printk("BLE: advertising work submission failed (%d)\n", ret);
        }
    }
}

/** @brief Single-connection peripheral callbacks. */
BT_CONN_CB_DEFINE(bring_up_conn_callbacks) = {
    .connected = connected,
    .disconnected = disconnected,
    .recycled = recycled,
};

/**
 * @brief Enable the Bluetooth host and advertise.
 * @return Zero on success or a negative Bluetooth error.
 */
static int start_ble(void)
{
    int ret = bt_enable(NULL);

    if (ret == 0) {
        (void)atomic_set(&ble_enabled, 1);
        ret = start_advertising();
        if (ret != 0) {
            (void)atomic_clear(&ble_enabled);
        }
    }

    return ret;
}

/**
 * @brief Print a bounded, terminal-safe representation of a scan result.
 * @param[in] entry Wi-Fi access-point result supplied by Zephyr.
 */
static void print_wifi_result(const struct wifi_scan_result *entry)
{
    char ssid[WIFI_SSID_MAX_LEN + 1U];
    const size_t len = MIN((size_t)entry->ssid_length,
                           (size_t)WIFI_SSID_MAX_LEN);

    for (size_t i = 0U; i < len; ++i) {
        const uint8_t ch = entry->ssid[i];

        ssid[i] = ((ch >= 32U) && (ch <= 126U)) ? (char)ch : '?';
    }
    ssid[len] = '\0';
    ++wifi_count;

    printk("Wi-Fi [%u]: SSID=\"%s\" band=%s channel=%u RSSI=%d dBm\n",
           wifi_count, (len == 0U) ? "<hidden>" : ssid,
           (entry->band == WIFI_FREQ_BAND_2_4_GHZ) ? "2.4 GHz" :
           (entry->band == WIFI_FREQ_BAND_5_GHZ) ? "5 GHz" : "other",
           (unsigned int)entry->channel, (int)entry->rssi);
}

/**
 * @brief Report scan results and notify the main thread of completion.
 * @param[in] cb Management callback providing event information.
 * @param[in] event Zephyr network management event identifier.
 * @param[in] iface Network interface that emitted the event.
 */
static void wifi_event_handler(struct net_mgmt_event_callback *cb,
                               uint64_t event, struct net_if *iface)
{
    if (iface != wifi_iface) {
        return;
    }

    if ((event == NET_EVENT_WIFI_SCAN_RESULT) && (cb->info != NULL)) {
        print_wifi_result((const struct wifi_scan_result *)cb->info);
    } else if (event == NET_EVENT_WIFI_SCAN_DONE) {
        if (cb->info != NULL) {
            const struct wifi_status *const status =
                (const struct wifi_status *)cb->info;

            if (status->status == 0) {
                printk("Wi-Fi: scan completed - %u access point(s)\n", wifi_count);
            } else {
                printk("Wi-Fi: scan failed (%d), %u result(s)\n",
                       status->status, wifi_count);
            }
        } else {
            printk("Wi-Fi: scan completed without status (not verified)\n");
        }

        k_sem_give(&wifi_done);
    } else {
        /* Ignore other events. */
    }
}

/**
 * @brief Scan both supported bands periodically, without association.
 * @note Never issue a new scan until the previous scan has completed.
 * @return A negative error if the scan cannot start or complete.
 */
static int scan_wifi(void)
{
    struct wifi_scan_params params = {
        .scan_type = WIFI_SCAN_TYPE_PASSIVE,
        .dwell_time_passive = 130U,
    };
    int ret;

    wifi_iface = net_if_get_first_wifi();
    if ((wifi_iface == NULL) ||
        !device_is_ready(net_if_get_device(wifi_iface))) {
        return -ENODEV;
    }

    if (!net_if_is_admin_up(wifi_iface)) {
        ret = net_if_up(wifi_iface);
        if ((ret != 0) && (ret != -EALREADY)) {
            return ret;
        }
    }

    net_mgmt_init_event_callback(&wifi_callback, wifi_event_handler,
                                 NET_EVENT_WIFI_SCAN_RESULT | NET_EVENT_WIFI_SCAN_DONE);
    net_mgmt_add_event_callback(&wifi_callback);

    for (;;) {
        wifi_count = 0U;
        printk("Wi-Fi: starting nRF7002 scan (2.4 / 5 GHz, passive)\n");

        ret = net_mgmt(NET_REQUEST_WIFI_SCAN, wifi_iface, &params, sizeof(params));
        if (ret != 0) {
            break;
        }

        ret = k_sem_take(&wifi_done, K_SECONDS(WIFI_SCAN_TIMEOUT_S));
        if (ret != 0) {
            printk("Wi-Fi: scan completion timeout; no overlapping retry\n");
            break;
        }

        k_sleep(K_SECONDS(WIFI_SCAN_INTERVAL_S));
    }

    /* Do not launch a new request after a submission error or timeout.
     * BLE remains active; reset the board to retry this Wi-Fi test.
     */
    return ret;
}

/**
 * @brief Run UWB identification, start BLE and begin Wi-Fi scanning.
 * @retval 0 Main thread finished after a Wi-Fi error; BLE can continue.
 * @note A failed UWB or BLE test never prevents attempting the other radios.
 */
int main(void)
{
    int ret;

    printk("\nGlaz BIG Rev B - radio bring-up\n"
           "A Blue Thing In The Cloud\n"
           "When Technology Becomes Art\n");

    ret = identify_uwb();
    if (ret != 0) {
        printk("UWB: FAIL (%d) - continuing with BLE and Wi-Fi\n", ret);
    }

    ret = start_ble();
    if (ret != 0) {
        printk("BLE: FAIL (%d) - continuing with Wi-Fi\n", ret);
    }

    ret = scan_wifi();
    printk("Wi-Fi: scan loop stopped (%d); BLE remains independent\n", ret);

    return 0;
}
