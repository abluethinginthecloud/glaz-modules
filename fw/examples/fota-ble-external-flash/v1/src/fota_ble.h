/**
 * @file
 * @brief Public API for application-controlled Bluetooth LE firmware updates.
 * @author Javier Longares Abaiz
 * @par Contact
 * j.longares@abluethinginthecloud.com
 * @par Website
 * https://abluethinginthecloud.com/
 * Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
 * SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
 */

#ifndef GLAZ_FOTA_BLE_H_
#define GLAZ_FOTA_BLE_H_

/**
 * @brief Start the on-demand Bluetooth LE firmware update endpoint.
 * @details Validates the external update reservation, initializes the
 *          Bluetooth host if needed and advertises the MCUmgr SMP service. Startup calls are serialized.
 * @pre Call from a normal application thread, not an interrupt handler.
 * @note This standalone example owns its advertising instance. Once enabled,
 *       the endpoint remains available until reset; no stop API is provided.
 * @warning The laboratory example does not authenticate management clients.
 * @retval 0 Startup succeeded or the endpoint was already active.
 * @return A negative Zephyr errno on failure.
 */
int fota_ble_start(void);

#endif /* GLAZ_FOTA_BLE_H_ */
