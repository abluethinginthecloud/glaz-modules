# Glaz BIG — nRF54L15 + nRF7002 + DW3110 board for Zephyr RTOS

<p align="center"><a href="https://abluethinginthecloud.com/modules/glaz-big/"><img src="../../../assets/glaz-big.webp" width="340" alt="Glaz BIG BLE, Wi-Fi 6 and UWB wireless module"></a></p>

Glaz BIG is a 29.5 × 44 mm, 34-pad wireless module designed by A Blue Thing In The Cloud (ABTC), Valencia, Spain. It integrates an nRF54L15, nRF7002 and Qorvo DW3110. This out-of-tree board definition targets **hardware revision B** and nRF Connect SDK **3.3.0**. Source-level integration is complete for the board and first read-only UWB smoke test; compilation and physical operation remain to be verified. No complete ranging stack or regulatory qualification is claimed.

| Item | Value |
| --- | --- |
| Board target | `glaz_big/nrf54l15/cpuapp` |
| Explicit revision | `glaz_big@B/nrf54l15/cpuapp` |
| SDK baseline | nRF Connect SDK 3.3.0 |
| BLE | nRF54L15 |
| Wi-Fi | nRF7002, internal SPIM00 at 8 MHz development setting |
| UWB | DW3110, channels 5 and 9; hardware SPIM30, 8 MHz controller maximum |
| Debug | SWD / J-Link, RTT console in tests |
| Carrier | 3.3 V nominal supply and SWD; no onboard application LED/UART assumed |

[Product page and datasheet](https://abluethinginthecloud.com/modules/glaz-big/) · [Board installation guide](../README.md)

## 1. Pinout and carrier integration

View the module from the shield side with the antenna end up. The KiCad carrier library numbers the pins 1–17 from top to bottom on the left and 18–34 from bottom to top on the right. Pad 1 is nearest the antenna end on the left. Unlike the Compact, the Big uses a sequential 1–34 library pinout. This table is the corrected Rev B design mapping, not a continuity-test result. Pad 15 is P0.04 (shared DW3110 MISO); pad 31 is P2.06 (carrier GPIO).

<p align="center"><img src="pinout.svg" width="850" alt="Glaz BIG Rev B 34-pad sequential pinout with DW3110 shared GPIO marked"></p>

| Left pad | Signal | Right pad | Signal |
| :---: | :--- | :---: | :--- |
| 1 | `P2.10` | 34 | `VCC` |
| 2 | `P0.01 *` | 33 | `P1.03` |
| 3 | `P2.07` | 32 | `VBAT` |
| 4 | `P2.09 *` | 31 | `P2.06` |
| 5 | `SWDIO` | 30 | `P1.02` |
| 6 | `SWDCLK` | 29 | `GND` |
| 7 | `nRESET` | 28 | `P1.13` |
| 8 | `P0.02 *` | 27 | `P0.03 *` |
| 9 | `GND` | 26 | `UWB_IO0` |
| 10 | `P2.08` | 25 | `UWB_IO1` |
| 11 | `GND` | 24 | `UWB_IO2` |
| 12 | `P1.12` | 23 | `UWB_IO3` |
| 13 | `P1.09` | 22 | `UWB_IO4` |
| 14 | `P1.10` | 21 | `UWB_IO5` |
| 15 | `P0.04 *` | 20 | `UWB_IO6` |
| 16 | `P0.00 *` | 19 | `UWB_IO7` |
| 17 | `VCC` | 18 | `GND` |

**Asterisk:** the six marked MCU GPIOs are connected to the internal DW3110. Do not assign them to carrier peripherals when the UWB device is fitted. The eight UWB_IO signals are transceiver GPIOs, not nRF54L15 GPIOs. UWB_IO5 and UWB_IO6 participate in the transceiver SPI-mode strap selection; leave them undriven at reset for the default SPI mode 0.

Connect VCC pads 17 and 34 and all GND pads 9, 11, 18 and 29. VBAT pad 32 is the Wi-Fi supply interface; the Rev B design links it to VCC in the standard assembly. Confirm the actual assembly before powering. Use a regulated nominal 3.3 V carrier with adequate transient response. Connect SWDIO (5), SWDCLK (6), optional nRESET (7), target reference and GND to the debug probe. Observe the released antenna keep-out and footprint.

## 2. Internal radio resource allocation

### nRF7002 Wi-Fi

The hardware SPI and coexistence allocation follows the Compact baseline and is unchanged for the corrected Big Rev B design.

| Signal | MCU pin |
| --- | --- |
| SCK / MOSI / MISO / CS | P2.01 / P2.02 / P2.04 / P2.05 |
| IOVDD enable / BUCKEN / HOST_IRQ | P1.08 / P1.06 / P1.14 |
| COEX_REQ / STATUS0 / GRANT / SW_CTRL1 | P1.05 / P1.07 / P1.04 / P1.15 |
| Reserved QSPI data 2 / data 3 | P2.03 / P2.00 |

The Devicetree defines the Nordic nRF7002 SPI binding, WLAN chosen node and driver-owned control lines. Application opt-in is required for MPSL coexistence. TX ceilings are inherited SDK development settings, not measured or approved module TX limits.

### DW3110 UWB

| Function | MCU pin | External pad |
| --- | --- | --- |
| SCK | P0.00 | 16 |
| MOSI | P0.01 | 2 |
| MISO | P0.04 | 15 |
| CS (active low) | P0.02 | 8 |
| RSTn (open drain, release to input) | P2.09 | 4 |
| IRQ (active high) | P0.03 | 27 |

The corrected Rev B assigns SCK, MOSI and MISO to P0, allowing hardware SPIM30. The DW3110 node declares an **8 MHz maximum** supported by SPIM30; the read-only device ID test selects **2 MHz** for startup. A full UWB driver must complete transceiver initialization before switching to the operational rate. The nRF7002 remains on its independent hardware SPIM00. P2.06 is an exposed carrier GPIO (pad 31), subject to application pin-function and electrical constraints. SPIM30 shares a hardware instance with UARTE30 and other serial functions; do not enable a competing peripheral instance. RSTn must never be driven high; IRQ is on P0 and may be configured for edge interrupts by a future UWB driver. No separate MCU wake-up pin is declared.

The local `qorvo,dw3110` binding describes the device; it is **not** a full Zephyr UWB driver. The first test requires no proprietary application, vendor SDK or third-party driver sources. Full ranging requires a separately reviewed/licensed DW3110 driver and hardware validation of throughput, timing, IRQ, antenna delay and RF configuration. Do not copy private project code into this public repository.

## 3. Board files

| File | Purpose |
| --- | --- |
| board.yml | Board target, revision B and nRF54L15 SoC |
| Kconfig.glaz_big / Kconfig.defconfig | SoC selection and stack protection default |
| glaz_big_nrf54l15_cpuapp.dts | SoC, flash, SRAM, Wi-Fi and UWB description |
| glaz_big_nrf54l15-pinctrl.dtsi | nRF7002 and DW3110 hardware SPI default and sleep pinctrl |
| glaz_big_nrf54l15_cpuapp_defconfig / .yaml | Baseline configuration and test metadata |
| board.cmake | Nordic and J-Link runners |
| ../../dts/bindings/uwb/qorvo,dw3110.yaml | Local SPI peripheral binding |
| tests/uwb-id | Standalone, read-only identification test |

## 4. First bring-up (NCS 3.3.0)

Use the existing board-root setup: both BOARD_ROOT and DTS_ROOT must point to the absolute `glaz-modules/fw` directory. In VS Code select the custom board `glaz_big/nrf54l15/cpuapp` and revision B. Start with the dedicated [UWB ID test](tests/uwb-id/README.md), which prints an RTT banner and attempts five SPI reads. The test does not enable Bluetooth, Wi-Fi or UWB transmission.

For separate CPU validation use the official Zephyr hello_world sample with the RTT console snippet, then the official BLE advertising sample and Nordic Wi-Fi scan sample as documented in [the common board guide](../README.md), substituting the Big board target and unique build directories. Do not copy the Compact's example external-flash GPIO assignments without checking the six shared UWB signals.

## 5. Validation record

| Gate | State |
| --- | --- |
| Pinout vs corrected Rev B design assignment | Source cross-check; revised CAD and continuity verification pending |
| NCS 3.3.0 SPIM00/SPIM30 Devicetree and GPIO API | Source cross-check |
| Board discovery and build | Pending |
| CPU / RTT and five DW3110 ID reads | Pending physical test |
| BLE advertising, Wi-Fi scan | Pending |
| UWB IRQ, ranging and antenna calibration | Pending |
| Concurrent BLE / Wi-Fi / UWB performance | Pending |
| Upstream Zephyr submission | Pending after validation and licence/DCO review |

Record the Git commit, SDK version, build command, hardware revision, observed RTT output and any measurement. Do not describe an SPI return code alone as a working UWB radio.

References: [nRF54L15 port capabilities](https://docs.nordicsemi.com/r/bundle/ps_nrf54l15/page/gpio.html-concept_port_capabilities), [Zephyr SPI API](https://docs.zephyrproject.org/latest/hardware/peripherals/spi.html), [Qorvo DW3110](https://www.qorvo.com/products/p/DW3110), [NCS v3.3.0](https://github.com/nrfconnect/sdk-nrf/tree/v3.3.0).

Copyright © 2026 A Blue Thing In The Cloud S.L.U. Board sources retain the [ABTC rights notice](../../LICENSES/LicenseRef-ABTC-Proprietary.txt). Third-party dependencies retain their respective licences.
