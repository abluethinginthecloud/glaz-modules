# Bluetooth LE FOTA (BLE DFU) on Glaz Modules — Nordic nRF54L15, Zephyr RTOS and MCUboot

<p align="center"><a href="https://abluethinginthecloud.com/modules/"><img src="../../../assets/glaz-module-family.jpg" width="850" alt="Glaz Modules by A Blue Thing In The Cloud: Glaz UltraCompact, Glaz Compact and Glaz BIG, based on Nordic nRF54L15"></a></p>

**A practical, two-version firmware-over-the-air (FOTA) example from [A Blue Thing In The Cloud (ABTC)](https://abluethinginthecloud.com/).** Learn how to implement Bluetooth Low Energy Device Firmware Upgrade (BLE DFU) with Nordic Semiconductor's nRF Connect SDK 3.3.0, Zephyr RTOS, MCUmgr, Simple Management Protocol (SMP) over GATT and MCUboot on the Glaz wireless module family.

This example deliberately separates the mechanics of wireless firmware delivery from authenticated secure boot. It uses the nRF54L15's internal RRAM, a single MCUboot stage and two application slots. The example does not need Wi-Fi, external NOR flash, a display, a button, a UART or a separate host processor. A J-Link is used for the initial installation and RTT diagnostics; subsequent application updates travel over Bluetooth.

> [!WARNING]
> **Laboratory demonstration only.** This example does not authenticate firmware with a private signing key and does not authenticate the BLE management client. Use a dedicated, unprovisioned Glaz development device in an isolated test environment. Never install it on a production device or one already provisioned with a secure-boot trust root. For authenticated firmware and production architecture, start with the separate [Secure Boot example](../secure-boot/README.md). Combining secure boot and BLE FOTA requires a deliberately integrated and validated configuration, not simply flashing one example over the other.

**Author:** [Javier Longares Abaiz](mailto:j.longares@abluethinginthecloud.com) · **Company:** [A Blue Thing In The Cloud (ABTC)](https://abluethinginthecloud.com/)

## Glaz module compatibility

**Compatible modules: Glaz UltraCompact, Glaz Compact and Glaz BIG.** All three modules share the Nordic nRF54L15 host MCU, including the CPUAPP RRAM and Bluetooth LE controller required by this example. No nRF7002 Wi-Fi radio or Qorvo UWB transceiver is required.

| Glaz wireless module | Compatibility |
| --- | :---: |
| [Glaz UltraCompact](https://abluethinginthecloud.com/modules/glaz-ultracompact/) | Yes |
| [Glaz Compact](https://abluethinginthecloud.com/modules/glaz-compact/) | Yes |
| [Glaz BIG](https://abluethinginthecloud.com/modules/glaz-big/) | Yes |

Compatibility refers to the module's hardware capabilities, independently of whether a dedicated board definition is supplied in this repository.

## Contents

- [Glaz module compatibility](#glaz-module-compatibility)
- [What FOTA and BLE DFU mean](#what-fota-and-ble-dfu-mean)
- [How the update works](#how-the-update-works)
- [Requirements](#requirements)
- [Two independent applications](#two-independent-applications)
- [Build using nRF Connect for VS Code](#build-using-nrf-connect-for-vs-code)
- [Build from the SDK terminal](#build-from-the-sdk-terminal)
- [Install v1 and observe RTT](#install-v1-and-observe-rtt)
- [Update v1 to v2 over Bluetooth](#update-v1-to-v2-over-bluetooth)
- [Activate FOTA from application code](#activate-fota-from-application-code)
- [Internal RRAM partition layout](#internal-rram-partition-layout)
- [Test and troubleshoot](#test-and-troubleshoot)
- [Source quality and Doxygen API documentation](#source-quality-and-doxygen-api-documentation)
- [Security and production considerations](#security-and-production-considerations)
- [FAQ and further reading](#faq-and-further-reading)

## What FOTA and BLE DFU mean

Firmware over the air (FOTA or OTA firmware update) is the ability to replace firmware on an embedded device without physically attaching a programming probe for every update. BLE DFU refers to device firmware upgrade using a Bluetooth Low Energy link.

For a battery-powered sensor, wearable, industrial asset tag or other connected product, a nearby phone or service computer can deliver new firmware to a device through BLE. This can simplify maintenance when direct access to SWD pads is impractical. The transport does not itself solve image integrity, authenticity, compatibility, power-loss recovery or update authorization. These are separate responsibilities of the product architecture.

In Zephyr, MCUmgr provides device-management commands and SMP defines their application-layer format. In this context SMP means **Simple Management Protocol**, not the Bluetooth Security Manager Protocol. The BLE transport provides the standard SMP GATT service; the image-management group writes the update to a secondary slot; MCUboot applies the update after a reset.

## How the update works

```mermaid
flowchart TD
    A["Phone: nRF Connect Device Manager"] -->|"BLE / GATT / SMP"| B["Running application v1: MCUmgr image management"]
    B -->|"Write image"| C["Secondary RRAM slot: v2"]
    B -->|"Request test upgrade and reset"| D["MCUboot"]
    C --> D
    D -->|"Swap application slots"| E["Running application v2"]
    E -->|"RTT"| F["J-Link RTT terminal"]
    E -->|"Confirm via Device Manager"| G["v2 retained on next reset"]
    E -->|"Reset without confirmation"| H["Revert to v1"]
```

1. Install the first complete build (MCUboot plus v1) through J-Link.
2. The v1 application runs and activates its BLE update endpoint when requested.
3. A compatible mobile client discovers the advertised SMP service and transfers the v2 application image to the secondary RRAM slot.
4. The client requests a test upgrade and a reset. MCUboot handles the slot swap.
5. The v2 application executes, displaying its own three-line RTT banner.
6. Confirm the test image in the client to retain it, or deliberately leave it unconfirmed and reset again to test rollback.

Downloading, marking an image pending, running it and confirming it are distinct events. A completed transfer alone does not establish that the new firmware is running. The RTT message and MCUboot image-management state provide two independent observations.

## Requirements

| Component | Reference configuration |
| --- | --- |
| Module | Glaz Modules (see compatibility table) |
| Host SoC | Nordic nRF54L15, CPUAPP |

| SDK | Nordic nRF Connect SDK v3.3.0 and matching toolchain |
| IDE | VS Code with nRF Connect extension pack, or the SDK terminal |
| Initial installation | One compatible SEGGER J-Link connected to SWD |
| Diagnostics | J-Link RTT (no UART required) |
| Wireless client | Nordic nRF Connect Device Manager for iOS or Android |
| Firmware storage | Internal CPUAPP RRAM, two slots |
| Build system | west, CMake, Ninja, sysbuild |

Follow the [Glaz board support and VS Code guide](../../boards/README.md) to install the SDK and register the custom board root. Consult the [Glaz Compact hardware integration and pinout](../../boards/Glaz-Compact/README.md) for power and SWD wiring. Do not select an nRF54L15 DK target in place of the Glaz board.

The module's nRF7002 Wi-Fi companion is not used by this example. The BLE controller and host execute on the nRF54L15. The example assumes the same low-frequency RC clock configuration as the Glaz Secure Boot development example.

## Two independent applications

```text
fw/examples/fota-ble/
  README.md
  .gitignore
  v1/
    CMakeLists.txt
    Doxyfile
    VERSION
    prj.conf
    sysbuild.conf
    app.overlay
    layout.dtsi
    src/
      main.c
      fota_ble.c
      fota_ble.h
    sysbuild/
      mcuboot.conf
      mcuboot.overlay
  v2/
    (same structure, with its own image version and RTT banner)
```

| Application | MCUboot image version | First RTT line |
| --- | --- | --- |
| [v1](v1/) | 1.0.0 | This is v1 ble-fota example. |
| [v2](v2/) | 2.0.0 | This is v2 ble-fota example. |

Both applications have the same BLE device name, `Glaz BLE FOTA`, and the same memory layout and update capability. Each can be opened as an independent nRF Connect application. The two sets of configuration files are intentionally duplicated so an engineer can copy one application as a starting point for a new project. Only version-specific source and metadata differ.

The `VERSION` files and explicit `CONFIG_MCUBOOT_IMGTOOL_SIGN_VERSION` settings identify the images; the RTT strings identify the running applications. Keep these synchronized when changing a version. The CMake project name is identical in both builds, while the separate build directories prevent artifacts from overwriting one another.

## Build using nRF Connect for VS Code

The build commands use the supplied Glaz Compact configuration (`glaz_compact/nrf54l15/cpuapp`) as an example. For a different module or carrier, select its appropriate board definition and verify the corresponding configuration. The BLE FOTA application itself is designed for all compatible Glaz Modules.

1. Clone the [Glaz modules repository](https://github.com/abluethinginthecloud/glaz-modules).
2. Register the absolute path to its `fw` folder under **nRF Connect: Board Roots**. See the [board guide](../../boards/README.md).
3. Add `fw/examples/fota-ble/v1` as an existing application. Add a build configuration and select NCS 3.3.0 and the appropriate custom board.
4. Enable **sysbuild**. MCUboot is an additional image, not a separate manual project.
5. Set distinct build output locations, for example `build/fota-ble/v1` and `build/fota-ble/v2`.
6. Under extra CMake arguments supply the repository's `fw` path to both board and Devicetree discovery, for example:

```text
-DBOARD_ROOT=C:/work/glaz-modules/fw
-DDTS_ROOT=C:/work/glaz-modules/fw
```

7. Generate and build v1. Repeat with the independent v2 application and its own build directory. Use a pristine build for both initially and after changing partition layout or sysbuild settings.
8. Inspect the application and MCUboot build configurations before flashing. Verify that only MCUboot and the application are included and that the generated Devicetree partition tables agree.

The sysbuild option must remain enabled for this example. Do not use the single-image Hello World instructions from the board guide for the initial installation.

## Build from the SDK terminal

Open the NCS 3.3.0 toolchain terminal. From the repository root, on Windows PowerShell:

```powershell
$BoardRoot = (Resolve-Path .\fw).Path.Replace('\', '/')
west build -p always --sysbuild -b glaz_compact/nrf54l15/cpuapp -d build/fota-ble/v1 fw/examples/fota-ble/v1 -- -DBOARD_ROOT="$BoardRoot" -DDTS_ROOT="$BoardRoot"
west build -p always --sysbuild -b glaz_compact/nrf54l15/cpuapp -d build/fota-ble/v2 fw/examples/fota-ble/v2 -- -DBOARD_ROOT="$BoardRoot" -DDTS_ROOT="$BoardRoot"
```

Linux/macOS equivalent, from the repository root:

```bash
BOARD_ROOT="$(pwd)/fw"
west build -p always --sysbuild -b glaz_compact/nrf54l15/cpuapp \
  -d build/fota-ble/v1 fw/examples/fota-ble/v1 -- \
  -DBOARD_ROOT="$BOARD_ROOT" -DDTS_ROOT="$BOARD_ROOT"
west build -p always --sysbuild -b glaz_compact/nrf54l15/cpuapp \
  -d build/fota-ble/v2 fw/examples/fota-ble/v2 -- \
  -DBOARD_ROOT="$BOARD_ROOT" -DDTS_ROOT="$BOARD_ROOT"
```

If west cannot locate its workspace from the clone, run from the SDK workspace using absolute application, board-root and build-output paths.

### Which binary should I use?

| Artifact | Purpose |
| --- | --- |
| Sysbuild v1 flash operation | Initial installation of MCUboot and application v1 |
| Application image `zephyr.signed.bin` from v2 build | Upload via the BLE management client |
| Application image `zephyr.signed.bin` from v1 build | Optional return to v1 on the same development setup |
| Raw `zephyr.bin` | Intermediate linker output; **not** the BLE update file |
| Combined HEX, MCUboot HEX or ELF | Programming/debugging artifacts; **not** BLE application update files |

For the CLI commands above, look for `build/fota-ble/v2/v2/zephyr/zephyr.signed.bin` and the equivalent v1 path. The exact image directory can be determined from the generated sysbuild `domains.yaml` if the IDE changes it. Nordic may also generate a DFU package; this guide uses the application BIN and does not require the combined HEX as a mobile upload.

Despite the SDK's conventional filename `zephyr.signed.bin`, this particular profile uses an **unsigned MCUboot-format container with an integrity hash**. The filename is not evidence that a signature was generated. Inspect the image header and TLVs using the SDK's imgtool if needed. No private signing keys are needed for this isolated example.

## Install v1 and observe RTT

Connect one J-Link to a dedicated development board with compatible target voltage, SWDIO, SWDCLK and ground. Power the carrier correctly. In the NCS terminal:

```powershell
west flash -d build/fota-ble/v1
```

Alternatively select the v1 sysbuild configuration and choose Flash in the nRF Connect extension. Ensure the entire sysbuild is programmed, not just the application child image. Do not flash v2 using SWD for the wireless update test. Do not erase or recover a protected or previously provisioned product to run this example; use a separate development module.

Open the RTT terminal and reset the target if required. The expected startup output is:

```text
This is v1 ble-fota example.
A Blue Thing In The Cloud
When Technology Becomes Art
BLE FOTA advertising: Glaz BLE FOTA
```

The first three lines are generated by `main.c`. The fourth is a diagnostic from `fota_ble.c` after advertising begins. RTT does not require a UART or additional external pins beyond the debug connection. Keep a terminal attached during the test, since non-blocking RTT output can be lost when no reader is attached.

## Update v1 to v2 over Bluetooth

Install Nordic Semiconductor's [nRF Connect Device Manager](https://docs.nordicsemi.com/r/bundle/mobile-dev-libs/page/index.html/nrf-connect-device-manager) app. Use Device Manager for MCUmgr/SMP updates, not the legacy nRF5 SDK DFU workflow. Make the v2 application BIN available to the mobile file picker.

1. With v1 running and FOTA enabled, scan and select **Glaz BLE FOTA**. Verify that it is your development board, particularly if more than one board is nearby.
2. Connect and open the firmware or image management interface.
3. Select the v2 MCUboot-format BIN. Start the update using the test-and-confirm workflow if available. App labels and automatic actions vary by client version.
4. If managing the steps separately, upload the image to the secondary slot, mark it for test and request a reset.
5. Observe the RTT terminal. The phone may disconnect while MCUboot performs the swap and the target reboots.
6. Reconnect after advertising restarts. Confirm the running image when its version and RTT banner match the intended v2 application. A test image that is not confirmed should revert on a later reset in the chosen swap mode.
7. Verify that v2 remains active after another reset.

Expected v2 startup output:

```text
This is v2 ble-fota example.
A Blue Thing In The Cloud
When Technology Becomes Art
BLE FOTA advertising: Glaz BLE FOTA
```

No J-Link reprogramming is involved between the v1 and v2 banners. The probe can stay connected for observation. If the mobile client automatically confirms the image, the deliberate rollback test must be done in a separate session using its test-only mode.

## Activate FOTA from application code

The objective of this example is not to force every product to advertise an update service whenever it runs. Both versions separate the application entry point from the BLE transport startup.

In `src/main.c`:

```c
#ifndef ENABLE_FOTA_BLE
#define ENABLE_FOTA_BLE 1
#endif

/* Inside main(), after the startup banner: */
if (ENABLE_FOTA_BLE == 1) {
    const int err = fota_ble_start();

    if (err != 0) {
        printk("BLE FOTA start failed: %d\n", err);
    }
}
```

The macro defaults to 1. Change its default to 0 to demonstrate a device that boots and prints the banner without enabling the Bluetooth subsystem or advertising the SMP endpoint. Rebuild and install this test configuration using SWD on the development device. In a product, the decision might depend on a maintenance screen, a physical service action or an authorized local command.

The public function is declared in [`v1/src/fota_ble.h`](v1/src/fota_ble.h). Include that header from another application source file and call `fota_ble_start()` from thread context at the appropriate time. The same API is available in v2.

```c
#include "fota_ble.h"

/* Example: called by the application's authorized maintenance workflow. */
int enter_maintenance_mode(void)
{
    return fota_ble_start();
}
```

The function initializes the Bluetooth subsystem synchronously when needed, advertises the standard MCUmgr SMP service UUID and returns an error code if startup fails. Zephyr's MCUmgr subsystem implements the management protocol and image transfer; the application does not implement its own firmware packet format. A mutex serializes start calls, and a connection-recycled callback schedules renewed advertising through a work item, after the previous connection object is released.

The macro controls the startup call, not the compilation of the firmware-update service. With the macro disabled, you can invoke the same function later. Call it from a normal application thread, not directly from an interrupt handler. This example deliberately has no stop API: once enabled, its endpoint remains available until reset. In a larger application that already uses BLE, coordinate service availability, advertising and existing connections in your shared Bluetooth manager. Merely withholding advertising does not disable a GATT service on other already-active BLE connections.

### What the Kconfig settings do

| Setting | Role |
| --- | --- |
| `SB_CONFIG_BOOTLOADER_MCUBOOT` | Includes the MCUboot image in sysbuild |
| `SB_CONFIG_SECURE_BOOT_APPCORE=n` | Does not include the separate NSIB first stage |
| `SB_CONFIG_BOOT_SIGNATURE_TYPE_NONE` | Selects the development hash-only image format |
| `SB_CONFIG_MCUBOOT_MODE_SWAP_USING_MOVE` | Selects slot swapping with test/revert capability |
| `CONFIG_NCS_SAMPLE_MCUMGR_BT_OTA_DFU` | Enables the Nordic SDK's MCUmgr BLE OTA profile |
| `CONFIG_MCUMGR_GRP_IMG` | Provides image management |
| `CONFIG_MCUMGR_GRP_OS` and `CONFIG_REBOOT` | Provide the OS management/reset path |
| `CONFIG_MCUMGR_TRANSPORT_BT_REASSEMBLY` | Allows SMP requests fragmented over BLE |
| `CONFIG_RTT_CONSOLE` | Sends application console output to RTT |

The SDK supplies the SMP GATT service. The application advertises its 128-bit service UUID and provides its complete device name in scan response data. This lets compatible clients recognize the management endpoint instead of relying exclusively on a name match. The enabled management surface is intentionally small; the example does not enable shell, file-system or storage-erase management groups.

## Internal RRAM partition layout

The application and MCUboot share identical fixed partitions, declared in each application's `layout.dtsi`. Both versions select the same layout. The application runs from slot 0; slot 1 is the staging area. There is no partition-manager-generated alternative layout and no external memory dependency.

| Region | Start | Size | Purpose |
| --- | --- | ---: | --- |
| MCUboot | 0x000000 | 128 KiB | Boot and swap operations |
| Primary slot | 0x020000 | 640 KiB | Executable application |
| Secondary slot | 0x0C0000 | 636 KiB | Received update or previous image |
| Storage reserve | 0x15F000 | 24 KiB | Reserved; not used by the demo |
| CPUAPP end (exclusive) | 0x165000 | — | 1,428 KiB total |

```text
CPUAPP RRAM (not to scale)
| MCUboot |      slot 0      |      slot 1      | storage |
| 128 KiB |      640 KiB     |      636 KiB     | 24 KiB  |
```

Swap using move requires a primary slot with room for an additional erase sector. The primary slot is one 4 KiB sector larger than the secondary slot. Image headers, integrity metadata and swap trailers reduce the actual maximum application payload below the nominal slot size. Check the linker report, generated partition table and imgtool output rather than assuming an application of 636 KiB will fit. The CPUFLPR reserved region is not reclaimed.

## Test and troubleshoot

The following is a reproducible **acceptance checklist**, not a record of tests already performed on hardware.

| Test | Expected observation |
| --- | --- |
| Pristine builds of v1 and v2 | Separate MCUboot and application images; matching slot addresses; versions 1.0.0 and 2.0.0 |
| First v1 installation | v1 banner on RTT; BLE device discoverable |
| v1 to v2 test update | v2 banner after remote reset; active image reports 2.0.0 |
| Confirm v2 and reset | v2 remains active |
| Test-only update, reset before confirmation | MCUboot reverts to previously confirmed application |
| Interrupt transfer before marking pending | Current application remains bootable; reconnect and retry |
| Disconnect after a completed or abandoned session | Advertising resumes when the connection is recycled |
| Rebuild with ENABLE_FOTA_BLE=0 | Startup banner, no FOTA advertising on this otherwise BLE-idle demo |
| Invoke fota_ble_start() later from thread context | Device becomes discoverable without rebooting |

For development-only repeated tests, a return from v2 to v1 is a useful additional check. This example does not intentionally enforce a version anti-rollback policy. Verify the actual client and bootloader settings before relying on such a downgrade.

| Symptom | Check |
| --- | --- |
| Glaz board not listed | Register the absolute repository fw path as board root, use SDK 3.3.0, and regenerate the build. |
| No RTT output | Check target power, SWD connection and RTT console selection. Attach the RTT reader and reset. |
| Device missing in the scan | Verify ENABLE_FOTA_BLE, startup error messages, BLE permissions on the phone and correct Device Manager application. |
| Device visible but no update interface | Verify advertised SMP service and the generated MCUmgr BLE configuration. Refresh the client's service discovery. |
| Upload fails | Check the selected application BIN, available slot space, BLE connection stability and generated buffer/MTU configuration. |
| Transfer succeeds but v1 remains | Verify pending/test state and that a reset actually occurred; inspect MCUboot state and RTT. |
| v2 runs once and disappears | The test image may not have been confirmed. Repeat and confirm after verifying v2. |
| Both builds show the same version | Check VERSION, imgtool sign-version, build directories and selected image file. |
| Layout mismatch or image too large | Use pristine sysbuild, verify both generated Devicetrees and reduce firmware size if needed. |

**Hardware experience and verification:** ABTC has exercised BLE firmware updates, including upgrade and downgrade, on nRF54L15 hardware. This NCS 3.3.0 example provides a reproducible update and rollback workflow using internal RRAM. The acceptance tests above allow the integrator to check the selected carrier, image state and power-loss behavior; the RTT excerpts describe expected output.

## Source quality and Doxygen API documentation

The ABTC-authored C source follows **MISRA-C-friendly** conventions: documented interfaces, explicit Boolean conditions, scoped declarations, single-return functions where applicable, explicit treatment of status values, and no application-level dynamic allocation or `goto`. The source uses Zephyr's native registration macros, `printk`, atomic APIs and work queues. These are framework interfaces, not evidence that the SDK or the complete firmware meets all MISRA rules. The constant startup condition and intentional perpetual heartbeat are deliberate features of the respective examples.

This is not a MISRA-C compliance claim. Formal compliance requires a declared MISRA edition, a suitable checker, configured build analysis, review of the SDK integration and an approved deviation record. The example uses Doxygen file headers, documented function contracts, parameter descriptions, return-value semantics and documented file-scope objects. CMake, Kconfig, Devicetree and version files also include attribution headers while retaining their native syntax.

Generate API documentation separately for v1 and v2 to avoid duplicate symbols in one Doxygen project. From the repository root:

```powershell
cd fw/examples/fota-ble/v1
doxygen Doxyfile
cd ../v2
doxygen Doxyfile
```

Each application generates its own `docs/doxygen/html/index.html`. The generated files are excluded from Git. Doxygen includes the firmware C files.

## Security and production considerations

BLE FOTA and secure boot address different needs. FOTA transports and stages firmware. Secure boot establishes whether a firmware image is authorized to run. This example demonstrates only delivery, update state and integrity checking. A hash can detect accidental corruption but does not prove that the image was created by the manufacturer. The absence of an authenticated BLE management session also means this sample must not be used in an operational product.

A production update architecture should include authenticated firmware signing with controlled keys, a protected chain of trust appropriate to the target, authorized access to management operations, a deliberate update/rollback policy, recovery and power-interruption testing, and secure lifecycle management. The product should expose the update service only under its intended authorization policy. Runtime availability and cryptographic authorization are separate controls.

For products covered by the [EU Cyber Resilience Act (Regulation (EU) 2024/2847)](https://eur-lex.europa.eu/eli/reg/2024/2847/oj), secure vulnerability handling and update distribution are part of a broader cybersecurity lifecycle. A working development FOTA example is not itself a demonstration of CRA compliance. ABTC's separate [Secure Boot example](../secure-boot/README.md) explains the nRF54L15 authenticated boot architecture and the role of Ed25519 and KMU verification keys.

## FAQ and further reading

**Can I perform BLE FOTA on the nRF54L15 with Zephyr RTOS?**  
Yes. This design uses the MCUmgr image manager, SMP over BLE and MCUboot on the nRF54L15 CPUAPP. NCS 3.3.0 and the appropriate board definition provide the target integration.

**Do I need external flash for Bluetooth firmware updates?**  
Not for this example. Both slots fit within the CPUAPP internal RRAM. A larger product might need different partitioning or external storage.

**Does BLE DFU need Wi-Fi or internet access?**  
No. The phone or local update client transfers the application image directly over Bluetooth LE. An internet connection may be used separately to obtain the update package.

**Do I need a J-Link for every update?**  
No. Initial installation and development diagnostics use J-Link; the application update uses BLE.

**Is MCUboot the same thing as NSIB secure boot?**  
No. MCUboot is a bootloader and firmware-update manager that can also verify cryptographic signatures when configured to do so. NSIB provides a distinct first-stage trust mechanism in the Nordic secure-boot architecture. This laboratory example does not implement that trust chain.

**Why is my firmware called signed.bin when there is no signing key?**  
The SDK uses that filename for its MCUboot-compatible imgtool output. In this profile the container has an integrity hash rather than a manufacturer signature.

**Can I enable firmware updating only after an application event?**  
Yes. Set ENABLE_FOTA_BLE to 0 and call the documented fota_ble_start() API at the chosen point in a thread. For a product with other BLE features, integrate service access with the application's Bluetooth and authorization policy.

**Which Glaz modules are supported?**  
All three Glaz modules (UltraCompact, Compact and BIG) are functionally compatible with BLE FOTA because the required BLE controller and RRAM are part of the shared nRF54L15 MCU. A dedicated board definition in this repository is not a prerequisite for module compatibility. Use the board configuration appropriate to your hardware.

### Official technical references

- [Nordic nRF Connect SDK v3.3.0](https://github.com/nrfconnect/sdk-nrf/tree/v3.3.0)
- [Nordic SDK: MCUmgr Bluetooth OTA DFU Kconfig profile](https://github.com/nrfconnect/sdk-nrf/blob/v3.3.0/samples/common/mcumgr_bt_ota_dfu/Kconfig)
- [Zephyr Device Management](https://docs.zephyrproject.org/latest/services/device_mgmt/index.html)
- [Zephyr SMP transport specification](https://docs.zephyrproject.org/latest/services/device_mgmt/smp_transport.html)
- [Zephyr SMP server sample](https://github.com/nrfconnect/sdk-zephyr/tree/ncs-v3.3.0/samples/subsys/mgmt/mcumgr/smp_svr)
- [MCUboot documentation](https://docs.mcuboot.com/)
- [Nordic nRF Connect Device Manager](https://docs.nordicsemi.com/r/bundle/mobile-dev-libs/page/index.html/nrf-connect-device-manager)
- [Glaz firmware examples](../README.md)
- [Glaz module family](https://abluethinginthecloud.com/modules/)
- [Glaz UltraCompact](https://abluethinginthecloud.com/modules/glaz-ultracompact/) · [Glaz Compact](https://abluethinginthecloud.com/modules/glaz-compact/) · [Glaz BIG](https://abluethinginthecloud.com/modules/glaz-big/)
- [ABTC embedded firmware engineering](https://abluethinginthecloud.com/services/firmware-development/)
- [Contact ABTC for Glaz development kits, BLE FOTA and product integration](https://abluethinginthecloud.com/contact-us/)

Copyright © 2026 A Blue Thing In The Cloud S.L.U. (ABTC), Valencia, Spain. Source files retain their applicable [ABTC rights notice](../../LICENSES/LicenseRef-ABTC-Proprietary.txt). Nordic, Zephyr and MCUboot components retain their respective licences.

**When Technology Becomes Art**
