/**
 * @file
 * @brief Application-controlled Bluetooth LE FOTA transport using an external update slot.
 * @details Starts the Zephyr MCUmgr SMP endpoint on demand and resumes advertising after a connection is released.
 * @author Javier Longares Abaiz
 * @par Contact
 * j.longares@abluethinginthecloud.com
 * @par Website
 * https://abluethinginthecloud.com/
 * Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
 * SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
 */

#include "fota_ble.h"
#include "fota_storage.h"

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/kernel.h>
#include <zephyr/mgmt/mcumgr/transport/smp_bt.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/util.h>

/** @brief Serializes explicit startup requests from application threads. */
static K_MUTEX_DEFINE(start_mutex);

/** @brief Atomic endpoint state shared with Bluetooth and work callbacks. */
static atomic_t fota_active = ATOMIC_INIT(0);

/** @brief Connectable advertising payload containing the standard SMP UUID. */
static const struct bt_data advertising_data[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS, BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
    BT_DATA_BYTES(BT_DATA_UUID128_ALL, SMP_BT_SVC_UUID_VAL),
};

/** @brief Complete device name returned during an active BLE scan. */
static const struct bt_data scan_response[] = {
    BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME,
            sizeof(CONFIG_BT_DEVICE_NAME) - 1U),
};

/**
 * @brief Check whether the standalone FOTA endpoint has been activated.
 * @retval true The endpoint is active.
 * @retval false The endpoint is inactive.
 */
static bool fota_is_active(void)
{
    return (atomic_get(&fota_active) != (atomic_val_t)0);
}

/**
 * @brief Start connectable advertising for the MCUmgr SMP service.
 * @pre The Bluetooth host is initialized.
 * @retval 0 Advertising started or is already active.
 * @return A negative Zephyr errno on failure.
 */
static int start_advertising(void)
{
    int result = bt_le_adv_start(BT_LE_ADV_CONN_FAST_1,
                                advertising_data, ARRAY_SIZE(advertising_data),
                                scan_response, ARRAY_SIZE(scan_response));

    /* This standalone example owns the advertising instance. */
    if (result == -EALREADY) {
        result = 0;
    } else if (result == 0) {
        printk("BLE FOTA advertising: %s\n", CONFIG_BT_DEVICE_NAME);
    } else {
        /* The caller reports the failure and can decide whether to retry. */
    }

    return result;
}

/**
 * @brief Resume advertising after the previous BLE connection is recycled.
 * @param[in] work Work item supplied by the Zephyr system work queue.
 * @note The work item is used only as a notification.
 */
static void advertise_work_handler(struct k_work *work)
{
    ARG_UNUSED(work);

    if (fota_is_active()) {
        const int result = start_advertising();

        if (result != 0) {
            /* The previous atomic value is intentionally not required. */
            (void)atomic_clear(&fota_active);
            printk("BLE FOTA advertising restart failed: %d\n", result);
        }
    }
}

/** @brief Defers advertising restart outside the Bluetooth callback. */
static K_WORK_DEFINE(advertise_work, advertise_work_handler);

/**
 * @brief Report the result of a BLE connection attempt.
 * @param[in] conn Connection object; not retained by this example.
 * @param[in] err HCI status; zero indicates a successful connection.
 */
static void connected(struct bt_conn *conn, uint8_t err)
{
    ARG_UNUSED(conn);

    if (fota_is_active()) {
        if (err == 0U) {
            printk("BLE FOTA client connected\n");
        } else {
            printk("BLE FOTA connection failed: %u\n", (unsigned int)err);
        }
    }
}

/**
 * @brief Report a BLE disconnection.
 * @param[in] conn Connection object; not retained by this example.
 * @param[in] reason HCI disconnection reason.
 * @note Advertising restart is deferred until the object is recycled.
 */
static void disconnected(struct bt_conn *conn, uint8_t reason)
{
    ARG_UNUSED(conn);

    if (fota_is_active()) {
        printk("BLE FOTA client disconnected: %u\n", (unsigned int)reason);
    }
}

/**
 * @brief Request renewed advertising after a connection object is released.
 * @note Nonnegative work submission status means the request was accepted
 *       or already queued; a negative status is reported.
 */
static void recycled(void)
{
    if (fota_is_active()) {
        const int result = k_work_submit(&advertise_work);

        if (result < 0) {
            (void)atomic_clear(&fota_active);
            printk("BLE FOTA work submission failed: %d\n", result);
        }
    }
}

/** @brief Zephyr connection callbacks for the single BLE FOTA connection. */
BT_CONN_CB_DEFINE(fota_connection_callbacks) = {
    .connected = connected,
    .disconnected = disconnected,
    .recycled = recycled,
};

/**
 * @brief Initialize Bluetooth and start advertising the FOTA endpoint.
 * @details Serializes startup and publishes the active flag before advertising
 *          so immediate connection callbacks observe the correct state.
 * @pre Call from a normal application thread.
 * @retval 0 Endpoint active.
 * @return A negative Zephyr errno on failure.
 * @see fota_ble.h
 */
int fota_ble_start(void)
{
    int result = k_mutex_lock(&start_mutex, K_FOREVER);

    if (result == 0) {
        if (!fota_is_active()) {
            /* Check the external reservation before exposing MCUmgr over BLE. */
            result = fota_storage_validate();

            if ((result == 0) && (!bt_is_ready())) {
                result = bt_enable(NULL);
            }

            if (result == 0) {
                /* Atomic return values contain the previous state, unused here. */
                (void)atomic_set(&fota_active, (atomic_val_t)1);
                result = start_advertising();

                if (result != 0) {
                    (void)atomic_clear(&fota_active);
                }
            }
        }

        const int unlock_result = k_mutex_unlock(&start_mutex);

        if ((result == 0) && (unlock_result != 0)) {
            result = unlock_result;
        }
    }

    return result;
}
