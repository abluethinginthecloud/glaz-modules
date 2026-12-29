# Glaz firmware examples — Zephyr RTOS and nRF Connect SDK

<p align="center"><a href="https://abluethinginthecloud.com/modules/"><img src="../../assets/glaz-module-family.jpg" width="850" alt="Glaz wireless module family, nRF54L15, Bluetooth LE, Wi-Fi 6 and UWB modules by A Blue Thing In The Cloud"></a></p>

The Glaz firmware examples demonstrate how to develop real embedded applications with the Glaz wireless modules from **A Blue Thing In The Cloud (ABTC)**, using Zephyr RTOS and Nordic Semiconductor's nRF Connect SDK. Each example is an independent Zephyr application, with its own CMake configuration, Kconfig settings, source code and instructions. They illustrate reusable engineering concepts rather than impose an application framework or a particular carrier board.

**Author:** [Javier Longares Abaiz](mailto:j.longares@abluethinginthecloud.com) · **Company:** [A Blue Thing In The Cloud (ABTC)](https://abluethinginthecloud.com/)

## Example catalogue

| Example | What you will learn | Glaz UltraCompact | Glaz Compact | Glaz BIG | SDK |
| --- | --- | :---: | :---: | :---: | --- |
| [Blinky](Blinky/README.md) | Blink the Arduino kit user LED with all three radios disabled | No | No | Yes | NCS 3.3.0 |
| [Glaz BIG Bring-up](bring-up-big/README.md) | DW3110 identification, Wi-Fi scan and connectable BLE with RTT | No | No | Yes | NCS 3.3.0 |
| [UWB initiator](uwb-initiator/README.md) | UWB-only double-sided TWR, actual hardware timestamps, RTT distance | No | No | Yes | NCS 3.3.0 |
| [UWB responder](uwb-responder/README.md) | UWB-only addressed ranging exchanges and timestamp reports | No | No | Yes | NCS 3.3.0 |
| [Post-quantum secure boot on nRF54L15](secure-boot-pqc/README.md) | Hybrid firmware signing with Ed25519 and ML-DSA-65, MCUboot, RTT measurements and a rejection test | Yes | Yes | Yes | NCS 3.3.0 |
| [Secure Boot](secure-boot/README.md) | NSIB / MCUboot, Ed25519 signing, KMU, first installation using J-Link | Yes | Yes | Yes | NCS 3.3.0 |
| [Bluetooth LE FOTA (BLE DFU)](fota-ble/README.md) | Two versions, on-demand MCUmgr/SMP over BLE, RRAM slot swap, RTT | Yes | Yes | Yes | NCS 3.3.0 |
| [Bluetooth LE FOTA with External Flash](fota-ble-external-flash/README.md) | Generic SFDP SPI NOR secondary slot, two BLE FOTA versions, internal RRAM execution | Yes* | Yes* | Yes* | NCS 3.3.0 |

**Yes** indicates compatibility with the module's hardware capabilities. *The external-flash example requires a compatible external SPI NOR connected on the carrier. Secure Boot and both BLE FOTA examples rely on the shared Nordic nRF54L15 and do not require Wi-Fi or UWB. BIG Bring-up requires both additional radios. The UWB-only examples require two BIG modules, use the [shared native DW3110 driver](../drivers/uwb/dw3110/README.md), and explicitly disable BLE and Wi-Fi. Their host wire/math tests pass and UWB ranging has been demonstrated on physical Glaz BIG hardware. Module compatibility is independent of the availability of a dedicated board definition in this repository. The example guides describe the test procedures and hardware requirements.

Future examples must list their required hardware and module compatibility explicitly. For example, an OTA firmware update over the nRF7002 Wi-Fi interface would target Compact and BIG, not UltraCompact. This is a compatibility rule for future examples, not an announcement of an existing Wi-Fi FOTA example.

| Capability | UltraCompact | Compact | BIG |
| --- | :---: | :---: | :---: |
| nRF54L15 CPUAPP / internal RRAM / BLE | Yes | Yes | Yes |
| nRF7002 Wi-Fi | No | Yes | Yes |
| Qorvo UWB | No | No | Yes |

## Secure boot and firmware signing on the nRF54L15

Choose the example that matches the engineering question you want to answer.

| Question | Start here |
| --- | --- |
| Can a protected MCUboot partition fit post-quantum signature verification? | [Glaz BIG boot time, flash and RAM measurements](secure-boot-pqc/README.md#boot-time-and-memory-measurements) |
| How can I test a valid Ed25519 image with an invalid ML-DSA-65 signature? | [Controlled signature rejection and recovery in VS Code](secure-boot-pqc/README.md#4-test-signature-rejection-and-recovery) |
| How do I provision Ed25519 keys and establish a two-stage boot chain? | [Nordic NSIB, MCUboot and KMU provisioning](secure-boot/README.md) |

The [post-quantum cryptography example](secure-boot-pqc/README.md) uses a single application slot. All three modules provide the nRF54L15 application core and internal RRAM used for signature verification. The [BLE FOTA examples](fota-ble/README.md) cover update delivery and slot management separately.

## Source documentation and coding conventions

The examples use a consistent ABTC file attribution format, Doxygen-compatible C and Python documentation and MISRA-C-friendly source conventions. See the [Secure Boot source-quality section](secure-boot/README.md#source-quality-and-doxygen-api-documentation) the [BLE FOTA source-quality section](fota-ble/README.md#source-quality-and-doxygen-api-documentation) and the [external-flash FOTA source-quality section](fota-ble-external-flash/README.md#source-quality-and-doxygen-api-documentation) for separate Doxygen projects and generation instructions. The [BIG Bring-up example](bring-up-big/README.md#source-quality-and-doxygen-api-documentation) also provides its own Doxygen project. The UWB examples additionally document [Zephyr-first, MISRA-C and BARR-C review](../drivers/uwb/dw3110/COMPLIANCE.md) and Doxygen configuration covering the native driver and shared ABTC code. The pinned Qorvo HAL retains its third-party licence. No formal MISRA compliance or hardware qualification is claimed.

## Select a Glaz module in VS Code

Start with the [Glaz board support and VS Code setup guide](../boards/README.md). It explains SDK installation, custom board discovery, the `nrf-connect.boardRoots` setting and selection of the appropriate board target.

For **post-quantum secure boot**, select the CPUAPP board target for your Glaz module, enable Sysbuild and [prepare both signing keys](secure-boot-pqc/README.md#1-prepare-the-signing-keys). The project supplies its own board and DTS roots. Leave Extra CMake arguments empty for a fresh valid build.

For examples targeting **Glaz Compact**, the supplied board definition uses the target:

```text
glaz_compact/nrf54l15/cpuapp
```

For examples that require explicit root arguments, use the absolute path to this repository's `fw` folder for both `BOARD_ROOT` and `DTS_ROOT`. For example, on Windows:

```text
-DBOARD_ROOT=C:/work/glaz-modules/fw
-DDTS_ROOT=C:/work/glaz-modules/fw
```

Open the leaf directory of the example as an existing nRF Connect application. Choose NCS 3.3.0, select the board definition appropriate to your module and carrier, and follow the example-specific build instructions. The original NSIB Secure Boot scripts use the supplied Compact board configuration; adapt the target and board checks together if using your own board definition. Secure Boot, both BLE FOTA examples and BIG Bring-up require sysbuild. Blinky, UWB initiator and UWB responder are single-image applications: disable sysbuild, select the BIG board, and follow their own build instructions. Secure Boot requires locally generated signing keys; BLE FOTA uses a deliberately unsigned laboratory image and does not require keys. Do not use the single-image Hello World settings from the general board guide for these examples.

## Hardware and support

- [Glaz BIG hardware pinout and integration](../boards/Glaz-Big/README.md)
- [Glaz Compact hardware pinout and integration](../boards/Glaz-Compact/README.md)
- [Glaz module family](https://abluethinginthecloud.com/modules/)
- [Glaz UltraCompact](https://abluethinginthecloud.com/modules/glaz-ultracompact/) · [Glaz Compact](https://abluethinginthecloud.com/modules/glaz-compact/) · [Glaz BIG](https://abluethinginthecloud.com/modules/glaz-big/)
- [ABTC embedded firmware engineering](https://abluethinginthecloud.com/services/firmware-development/)
- [Contact ABTC for development kits and technical support](https://abluethinginthecloud.com/contact-us/)

Copyright © 2026 A Blue Thing In The Cloud S.L.U. Source files retain their applicable [ABTC rights notice](../LICENSES/LicenseRef-ABTC-Proprietary.txt). Nordic, Zephyr and MCUboot dependencies retain their respective licences.

**When Technology Becomes Art**
