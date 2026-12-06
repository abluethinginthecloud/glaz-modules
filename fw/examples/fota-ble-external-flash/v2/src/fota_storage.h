/**
 * @file
 * @brief Read-only validation of the external MCUboot update reservation.
 * @author Javier Longares Abaiz
 * @par Contact
 * j.longares@abluethinginthecloud.com
 * @par Website
 * https://abluethinginthecloud.com/
 * Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
 * SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
 */

#ifndef GLAZ_FOTA_STORAGE_H_
#define GLAZ_FOTA_STORAGE_H_

/**
 * @brief Validate the external update reservation before BLE advertising.
 * @details Uses the Zephyr flash map and flash driver, without any vendor ID,
 *          physical chip-capacity constant or raw SPI transactions.
 * @pre Call from a normal application thread.
 * @retval 0 The configured reservation is accessible and has compatible geometry.
 * @return A negative Zephyr errno on failure.
 * @note This function does not erase, write or test the contents of the NOR.
 */
int fota_storage_validate(void);

#endif /* GLAZ_FOTA_STORAGE_H_ */
