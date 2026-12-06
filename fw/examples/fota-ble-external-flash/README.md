# Bluetooth LE FOTA with External Flash on Glaz Modules — nRF54L15, Zephyr RTOS and MCUboot

<p align="center"><a href="https://abluethinginthecloud.com/modules/"><img src="../../../assets/glaz-module-family.jpg" width="850" alt="Glaz Modules by A Blue Thing In The Cloud: Glaz UltraCompact, Glaz Compact and Glaz BIG, based on Nordic nRF54L15"></a></p>

**Author:** [Javier Longares Abaiz](mailto:j.longares@abluethinginthecloud.com) · **Company:** [A Blue Thing In The Cloud (ABTC)](https://abluethinginthecloud.com/)

This example demonstrates **firmware over the air (FOTA), also known as Bluetooth Low Energy Device Firmware Upgrade (BLE DFU), using an external SPI NOR flash memory as the MCUboot secondary application slot** on Glaz Modules. It uses Nordic Semiconductor's nRF Connect SDK 3.3.0, Zephyr RTOS, MCUmgr, Simple Management Protocol (SMP) over Bluetooth GATT and MCUboot.

Unlike the [internal-RRAM BLE FOTA example](../fota-ble/README.md), this version stores the received firmware in external serial flash while retaining the executable application in the nRF54L15's internal RRAM. The application and bootloader use the same Devicetree partition layout and the same generic Zephyr SPI NOR driver. Both detect the fitted device through Serial Flash Discoverable Parameters (SFDP), without a hard-coded flash manufacturer, JEDEC ID or physical chip capacity.

## Glaz module compatibility

| Glaz wireless module | Compatibility |
| --- | :---: |
| [Glaz UltraCompact](https://abluethinginthecloud.com/modules/glaz-ultracompact/) | Yes |
| [Glaz Compact](https://abluethinginthecloud.com/modules/glaz-compact/) | Yes |
| [Glaz BIG](https://abluethinginthecloud.com/modules/glaz-big/) | Yes |

All three modules contain the Nordic nRF54L15 and support BLE and SPI. This example requires an **external compatible SPI NOR memory on the carrier PCB**. Select accessible GPIOs and a suitable SPI peripheral for your specific module and carrier. The reference wiring below uses SPIM21; it is not an assertion that every module exposes all of those particular GPIOs. Neither Wi-Fi nor UWB is required.

> [!WARNING]
> This is a laboratory FOTA example without authenticated secure boot or authenticated BLE management. MCUboot checks the image integrity hash but does not verify a manufacturer signature. Use only a dedicated clean development device and a flash reservation that can be erased. Do not install on a previously provisioned product, and do not use a NOR area containing data that must be preserved. See the separate [Secure Boot example](../secure-boot/README.md) for authenticated boot.

## Why place the secondary MCUboot slot in external flash?

A firmware update normally needs a place to store the new image before activating it. If both slots are located in the MCU's internal program memory, the application must share that memory with an equally large update reservation. Large applications with graphics, network stacks, cryptography, protocols or additional product functionality can quickly run out of space.

An external SPI NOR secondary slot provides additional nonvolatile staging capacity. MCUboot still executes from internal RRAM and transfers control to the application in the internal primary slot. The external memory is used for update staging and swap/revert; this is **not execute-in-place (XIP) from external flash**.

This architecture is particularly useful in embedded products where updates should remain possible as firmware grows. The extra flash does not increase RAM or allow the running executable to exceed its internal primary slot. Additional external space can be used by other application partitions if the complete memory map is designed accordingly.

## Architecture and update sequence

```mermaid
flowchart TD
    A["Mobile update client"] -->|"BLE / SMP"| B["Running application v1"]
    B --> C["MCUmgr image management"]
    C -->|"Zephyr flash map and SPI NOR driver"| D["External NOR: secondary slot"]
    D -->|"Pending image"| E["Reset / MCUboot"]
    E -->|"Swap using move"| F["Internal RRAM: primary slot"]
    E -->|"Previous application"| D
    F --> G["Application v2"]
    G -->|"J-Link RTT"| H["Version banner"]
```

1. Install the complete v1 sysbuild through SWD. It contains MCUboot and the initial application.
2. The application validates that the external secondary reservation is accessible and fits the capacity reported by the driver.
3. When FOTA is enabled, the application advertises the standard MCUmgr SMP service over BLE.
4. A compatible client uploads the v2 MCUboot-format application image. The MCUmgr image manager writes the image to the external secondary slot through Zephyr's flash subsystem.
5. The client marks the image for testing and requests a reset. MCUboot initializes the same SPI NOR, checks the candidate image and swaps the application into internal RRAM.
6. Confirm the new image after observing its version. In a separate test, leave an image unconfirmed and reset again to verify reversion.

No custom firmware packet format, vendor-specific flash driver or application-managed copy from the NOR to the primary slot is required.

## Hardware: external SPI NOR connection

The reference carrier uses a conventional four-wire SPI bus at 8 MHz. These are **nRF54L15 GPIO names**, not module connector-pin numbers. Refer to the applicable carrier and [Glaz hardware integration documentation](../../boards/README.md) for the corresponding physical pin assignments.

| Signal | nRF54L15 connection | Description |
| --- | --- | --- |
| SCK / CLK | P2.06 | SPIM21 serial clock |
| MOSI / SI / DI | P2.08 | Data from MCU to flash |
| MISO / SO / DO | P2.09 | Data from flash to MCU |
| CS# | P2.10 | Active-low chip select, logical CS1 |
| Reserved CS0 | P2.07 | Other SPI device select, held inactive; not needed by FOTA |
| VCC | Compatible supply | Use the voltage specified by the fitted memory and carrier |
| GND | Common ground | Connect MCU and flash ground |

```text
            Glaz Module / nRF54L15            External SPI NOR
            SPIM21
            P2.06 SCK  --------------------> CLK
            P2.08 MOSI --------------------> SI / DI
            P2.09 MISO <-------------------- SO / DO
            P2.10 CS1  --------------------> CS#
            GND        --------------------- GND
            Compatible supply -------------- VCC
```

Use a memory that is electrically compatible with the selected GPIO voltage and supported by Zephyr's JEDEC SPI NOR driver and runtime SFDP implementation. Ensure that any WP#, HOLD# or RESET# signals are correctly biased for normal single-SPI operation according to the actual component datasheet. Check decoupling, routing, supply current and SPI frequency for the chosen part.

The example does not need a display, UART or another SPI peripheral. The reference CS0 pin is retained to match the shared-bus routing; verify that this pin is available or adapt the chip-select table on a different carrier. The reference configuration enables Nordic constant-latency support for the cross-power-domain P2 routing. This is a development configuration, not a measured low-power design.

## Generic flash support: runtime SFDP, not a fixed memory model

The shared [layout.dtsi](layout.dtsi) declares the flash using Zephyr's generic binding:

```dts
glaz_fota_nor: flash@1 {
    compatible = "jedec,spi-nor";
    status = "okay";
    reg = <1>;
    spi-max-frequency = <8000000>;

    partitions {
        compatible = "fixed-partitions";
        #address-cells = <1>;
        #size-cells = <1>;

        slot1_partition: partition@0 {
            label = "image-1";
            reg = <0x000000 GLAZ_FOTA_SECONDARY_SLOT_SIZE>;
        };
    };
};
```

The node intentionally has no static chip density, no fixed JEDEC ID and no device-specific SFDP table. The application and MCUboot both enable the same flash-driver configuration:

```kconfig
CONFIG_SPI=y
CONFIG_FLASH=y
CONFIG_FLASH_MAP=y
CONFIG_FLASH_PAGE_LAYOUT=y
CONFIG_SPI_NOR=y
CONFIG_SPI_NOR_SFDP_RUNTIME=y
CONFIG_SPI_NOR_FLASH_LAYOUT_PAGE_SIZE=4096
```

SFDP is the standardized mechanism through which compatible serial NOR devices expose characteristics such as capacity, erase commands, programming page size and supported addressing modes. Zephyr probes those characteristics at runtime. The application uses the generic flash-map and flash-driver APIs instead of issuing raw SPI flash commands.

The 4096-byte logical flash layout setting is **not a flash-capacity requirement**. It selects a sector geometry compatible with this nRF54L15 MCUboot swap-using-move example. A supported device must provide erase behavior compatible with that geometry. A chip using a different erase layout, command set or voltage may require a different configuration, driver or swap architecture. SPI NAND, eMMC and arbitrary non-SFDP memories are not drop-in substitutes for this SPI NOR binding.

### Runtime capacity and geometry validation

Before starting BLE FOTA, [fota_storage_validate()](v1/src/fota_storage.c) performs a read-only preflight:

- Opens the secondary flash area selected by Devicetree, which also checks device readiness.
- Reads the detected device capacity through the generic flash driver.
- Checks whether the configured update reservation fits inside the reported capacity, using overflow-safe bounds checks.
- Checks that the primary and secondary areas are backed by different devices, are sector-aligned, and have the geometry required by the selected swap mode.
- Reports the detected capacity, configured offset and reservation size over RTT.

The C implementation does not compare the memory to a specific JEDEC ID, physical density, manufacturer, partition offset or fixed slot length. It validates the configured reservation against the actual device and the swap algorithm's requirements. It does not erase the flash or perform a write/read memory test. Firmware upload itself is handled by MCUmgr.

If the preflight fails, the application reports an error and does not start the FOTA endpoint. MCUboot also needs a working, correctly configured NOR at boot, so the application's preflight is not a substitute for checking the complete hardware and partition configuration before initial programming.

## Shared partition layout

The application v1, the application v2 and their MCUboot child images include the **same [layout.dtsi](layout.dtsi)**. This avoids separate definitions that could disagree about where an image is staged.

The default layout keeps the SDK's 1,428 KiB CPUAPP RRAM allocation and the CPUFLPR reservation. It reserves 24 KiB for internal storage and allocates the remaining application space as follows.

| Memory | Region | Start | Default length |
| --- | --- | --- | ---: |
| Internal RRAM | MCUboot | 0x000000 | 128 KiB |
| Internal RRAM | Primary application slot | 0x020000 | 1,276 KiB |
| Internal RRAM | Storage reserve | 0x15F000 | 24 KiB |
| External NOR | Secondary application slot | 0x000000 (NOR-relative) | 1,272 KiB |

```text
Internal RRAM, CPUAPP: 1428 KiB
+------------+--------------------------------+---------+
| MCUboot    | Primary application            | Storage |
| 128 KiB    | 1276 KiB                       | 24 KiB  |
+------------+--------------------------------+---------+

External SPI NOR: actual physical capacity discovered at runtime
+---------------------------+------------------------------+
| Secondary application     | Remaining external space     |
| 1272 KiB by default       | Not assigned by this example |
+---------------------------+------------------------------+
```

The default primary slot contains one additional 4 KiB sector for MCUboot swap using move. Image headers, trailers and other metadata reduce the actual maximum firmware payload below the nominal reservation size. Compare the image size against the generated build reports and MCUboot's image requirements.

The secondary slot length is **a configurable partition reservation, not the physical memory density**. Larger compatible memories work with the same build and leave the remaining capacity unused by this example. The default configuration needs at least enough space for its 1,272 KiB reservation at offset zero. For a smaller memory, choose a smaller secondary slot, and rebuild both application versions and MCUboot.

### Adapt to another NOR or a smaller memory

1. Confirm that the actual memory is supported by runtime SFDP and supports the required erase layout and supply voltage.
2. Edit the single shared file [layout.dtsi](layout.dtsi). Set the desired secondary reservation through the following macro:

```c
#define GLAZ_FOTA_SECONDARY_SLOT_SIZE 0x13E000
```

For example, a 1 MiB NOR can use a 0x0FF000 (1,020 KiB) secondary reservation at offset zero. The primary slot size is calculated from this value plus the configured swap sector. The firmware must fit the resulting slots; smaller NOR devices can use a smaller suitable reservation if the built image and MCUboot metadata fit.

3. When integrating with other NOR data, select a separately allocated, sector-aligned update region. Change the secondary partition's unit address and first reg cell together. Keep the region disjoint from any filesystem, records, credentials or other application partitions.
4. If the SPI routing or speed differs, adjust the pinctrl and SPI device configuration in the same file.
5. Perform pristine builds of both versions and the bootloader, and verify both generated Devicetrees. A change to partition geometry is an initial-installation change, not an ordinary in-field application update. Do not mix update images built for different partition layouts.

The default bootloader sector-count bound accommodates the largest primary slot defined by this example's internal RRAM layout. It is not a chip-size filter. The configured logical erase-page size and swap mode must be kept consistent in both bootloader and application builds.

> **Important for testing on an existing carrier:** the default external update reservation begins at offset zero. This area can be erased by firmware upload. If the carrier contains existing data, use a dedicated test device or select a verified, unused OTA region before building. Do not reuse a provisioned production device simply because its SPI wiring matches.

## Project structure

```text
fw/examples/fota-ble-external-flash/
  README.md
  layout.dtsi
  v1/
    CMakeLists.txt
    Doxyfile
    VERSION
    prj.conf
    sysbuild.conf
    app.overlay
    src/
      main.c
      fota_ble.c
      fota_ble.h
      fota_storage.c
      fota_storage.h
    sysbuild/
      mcuboot.conf
      mcuboot.overlay
  v2/
    (same structure, firmware version 2.0.0)
```

Both versions are independently buildable from their application directories within this example. They intentionally share the parent Devicetree layout. Keep that file when copying the example. The two versions use the same transport, storage validation, SPI configuration and BLE device name.

| Application | MCUboot image version | First RTT line |
| --- | --- | --- |
| [v1](v1/) | 1.0.0 | This is v1 ble-fota external-flash example. |
| [v2](v2/) | 2.0.0 | This is v2 ble-fota external-flash example. |

## Build with nRF Connect SDK 3.3.0

### VS Code

1. Install nRF Connect for VS Code, nRF Connect SDK v3.3.0 and the matching toolchain.
2. Clone the Glaz Modules repository and register its fw directory as the board root. Follow the [board setup guide](../../boards/README.md).
3. Open v1 as an existing nRF Connect application. Select the board definition appropriate to your module and carrier.
4. Enable **sysbuild** so MCUboot and the application are compiled together.
5. Set the board and DTS roots to the absolute repository fw path if they are not already configured.
6. Repeat for v2 using a different build directory. Use a pristine build for both initially and after changing the shared layout.

### Command-line builds

The following example uses the supplied Glaz Compact revision D board definition. Substitute your carrier-specific board configuration where needed. From the repository root in an NCS 3.3.0 toolchain terminal:

```powershell
$BoardRoot = (Resolve-Path .\fw).Path.Replace('\', '/')
west build -p always --sysbuild -b glaz_compact/nrf54l15/cpuapp -d build/fota-ble-external-flash/v1 fw/examples/fota-ble-external-flash/v1 -- -DBOARD_ROOT="$BoardRoot" -DDTS_ROOT="$BoardRoot"
west build -p always --sysbuild -b glaz_compact/nrf54l15/cpuapp -d build/fota-ble-external-flash/v2 fw/examples/fota-ble-external-flash/v2 -- -DBOARD_ROOT="$BoardRoot" -DDTS_ROOT="$BoardRoot"
```

Linux/macOS equivalent:

```bash
BOARD_ROOT="$(pwd)/fw"
west build -p always --sysbuild -b glaz_compact/nrf54l15/cpuapp \
  -d build/fota-ble-external-flash/v1 fw/examples/fota-ble-external-flash/v1 -- \
  -DBOARD_ROOT="$BOARD_ROOT" -DDTS_ROOT="$BOARD_ROOT"
west build -p always --sysbuild -b glaz_compact/nrf54l15/cpuapp \
  -d build/fota-ble-external-flash/v2 fw/examples/fota-ble-external-flash/v2 -- \
  -DBOARD_ROOT="$BOARD_ROOT" -DDTS_ROOT="$BOARD_ROOT"
```

If the repository is outside the SDK west workspace, run from that workspace using absolute application, build and board-root paths. Inspect the resolved application and MCUboot Devicetrees and Kconfig files. Verify that slot0_partition is on internal RRAM, slot1_partition is on the external NOR, and that both images resolve the same addresses and sizes.

## Install v1 and update to v2

Connect the dedicated target and its external flash to the correct supply and connect a J-Link to SWD. Install the complete v1 sysbuild, including MCUboot:

```powershell
west flash -d build/fota-ble-external-flash/v1
```

Use SEGGER RTT to observe the running application. With a compatible memory and a valid reservation, the expected messages are:

```text
This is v1 ble-fota external-flash example.
A Blue Thing In The Cloud
When Technology Becomes Art
External FOTA slot ready: capacity=<detected bytes> bytes, offset=<configured bytes> bytes, slot=<reservation bytes> bytes
BLE FOTA advertising: Glaz FOTA Ext
```

The capacity value reflects the memory actually detected. It is not a compile-time literal. The example uses the same BLE name in v1 and v2 so the update client can rediscover the device after reset.

Install Nordic Semiconductor's **nRF Connect Device Manager** for Android or iOS, which supports the MCUmgr/SMP update workflow.

1. Copy the v2 application's MCUboot-format zephyr.signed.bin to the mobile device. Find the application image directory in the generated domains.yaml. The sysbuild directory is build/fota-ble-external-flash/v2.
2. Scan for Glaz FOTA Ext and connect to the correct development target.
3. Select the v2 application image using the image-management or firmware-update interface.
4. Upload, mark the image for test and request a reset (the mobile client may combine these actions).
5. Observe the RTT banner after MCUboot has applied the update.
6. Reconnect and confirm the new image. Reset again to verify that v2 remains active.

Do not upload the raw zephyr.bin, MCUboot image, merged HEX or ELF. The conventional zephyr.signed.bin name denotes the imgtool-generated MCUboot-format image; in this example it contains an integrity hash, not a manufacturer signature.

The expected v2 startup trace begins with:

```text
This is v2 ble-fota external-flash example.
A Blue Thing In The Cloud
When Technology Becomes Art
```

The application then reports the external flash geometry and enables the same BLE service. For a rollback test, use test-only mode and deliberately do not confirm the candidate image before another reset. The previously confirmed firmware should be restored by MCUboot. A mobile client that automatically confirms an update cannot be used to demonstrate the unconfirmed-image rollback in that session.

## Enable FOTA from application code

The example keeps the application interface consistent with the internal-RRAM [BLE FOTA example](../fota-ble/README.md). In main.c, ENABLE_FOTA_BLE defaults to 1:

```c
#ifndef ENABLE_FOTA_BLE
#define ENABLE_FOTA_BLE 1
#endif

/* Inside main(), after the RTT banner. */
if (ENABLE_FOTA_BLE == 1) {
    const int err = fota_ble_start();

    if (err != 0) {
        printk("BLE FOTA start failed: %d\n", err);
    }
}
```

Set the macro to 0 to suppress startup of the BLE update endpoint. Call fota_ble_start() later from a normal application thread, for example when entering a maintenance mode. The SPI NOR driver is initialized by Zephyr in this example; the macro controls the BLE endpoint, not bootloader access to the flash.

The function runs the external-slot preflight before enabling the Bluetooth host, advertises the standard SMP UUID and returns a negative errno on failure. It does not expose a custom firmware-transfer protocol. The standalone application owns its advertising instance and restarts advertising after the connection object is recycled. Once activated, it remains available until reset.

For a product that already uses BLE, integrate the management service with its existing connection and authorization policy. Disabling advertising alone does not remove a service from an existing Bluetooth connection.

## Source quality and Doxygen API documentation

ABTC-authored source follows the repository's MISRA-C-friendly conventions: explicit conditions, bounded arithmetic, scoped variables, documented return values and error handling, and no application-level dynamic allocation or goto. This is a source-level style review, not a formal MISRA compliance claim or qualification of Zephyr's own macros, APIs or drivers.

Generate Doxygen documentation separately from each application directory:

```powershell
cd fw/examples/fota-ble-external-flash/v1
doxygen Doxyfile
cd ../v2
doxygen Doxyfile
```

Open docs/doxygen/html/index.html. The Doxygen projects include the public transport and storage APIs, static helpers, connection callbacks, and application entry points. Generated documentation is excluded from Git.

## Acceptance tests and troubleshooting

The following table defines expected observations for validation; it does not claim that these tests have already been performed.

| Test | Expected observation |
| --- | --- |
| Pristine v1 and v2 sysbuild | Both image domains resolve the same internal/external layout |
| First v1 installation | RTT shows the v1 banner and detected flash capacity |
| Upload v2 over BLE | Image management stages the candidate in external slot 1 |
| Request test and reset | MCUboot swaps v2 into internal RRAM; v2 RTT banner appears |
| Confirm and reset | v2 remains active |
| Test-only update and reset without confirmation | Revert to the previously confirmed image |
| Disconnect during upload | Current application remains executable; reconnect and retry |
| Use a second compatible NOR with sufficient capacity | Same application code and partition layout; detected capacity may differ |
| Use a smaller compatible NOR with adjusted reservation | Both builds use the new geometry; no C changes required |
| ENABLE_FOTA_BLE=0 | Startup banner without BLE FOTA advertising; later thread call starts it |
| Check selected carrier and blank OTA area | No unrelated external data is allocated to the update reservation |

| Symptom | What to check |
| --- | --- |
| NOR not ready or SFDP probe fails | Supply, ground, SPI pin routing, CS#, WP#/HOLD#/RESET#, voltage, speed and SFDP support |
| Negative capacity or geometry preflight result | Configured slot offset and size, actual detected capacity, sector alignment and matching swap layout |
| Bootloader cannot access secondary slot | Shared layout inclusion, MCUboot SPI and runtime SFDP configuration, target power and wiring |
| Device missing in the mobile scan | RTT startup error, ENABLE_FOTA_BLE, BLE permissions and standard SMP service advertising |
| Transfer rejected | Correct MCUboot-format BIN, slot capacity, image version, connection stability and generated image configuration |
| v2 starts once and then reverts | Confirm the test image in the update client |
| Flash contents unexpectedly affected | Stop testing and review the partition reservation; the default begins at NOR offset zero |

**Validation status:** Source and configuration have been cross-checked against the Glaz FOTA example, the NCS 3.3.0 driver APIs and reference SPI routing. Both standalone builds, Doxygen generation and physical update/revert tests remain to be performed. No measured throughput, power-consumption figure or hardware qualification is claimed.

## Security and production integration

This example deliberately demonstrates the external-flash update mechanics independently of secure boot. External staging does not authenticate firmware. An image hash detects corruption, but a hash alone is not evidence that an image is authorized. The BLE management service is also unauthenticated in this laboratory configuration.

For production, implement appropriate authenticated image signing, protection of the boot trust chain, authorized access to device management, version and recovery policy, and interruption testing. A product with sensitive data on the same NOR also needs a deliberately designed partition map and access policy. The [Secure Boot example](../secure-boot/README.md) provides a separate introduction to the NSIB, MCUboot, Ed25519 and KMU architecture. Combining the two examples requires integrated validation.

## Frequently asked questions

**Can I use a different SPI NOR manufacturer or capacity?**  
Yes, provided the part is electrically compatible, supported by the runtime SFDP driver, and the configured OTA region fits and meets the swap geometry. The application does not identify a specific part. Larger compatible devices can use the same reservation; smaller ones require changing the shared partition configuration and rebuilding.

**Is the new firmware executed directly from external flash?**  
No. MCUboot moves the received image into the internal primary application slot before it is executed. External flash is staging and rollback storage.

**Does BLE DFU require internet or Wi-Fi?**  
No. MCUmgr/SMP transfers firmware locally over Bluetooth LE.

**Can I use this example on Glaz UltraCompact?**  
Yes, the nRF54L15 provides the required BLE, SPI and internal RRAM resources. The carrier needs a compatible external NOR wired to accessible SPI signals. Adapt the Devicetree board and SPI routing to your hardware.

**Does using external flash make the update secure?**  
No. Secure firmware authorization and management access are separate from storage location.

## Technical references and support

- [Nordic nRF Connect SDK v3.3.0](https://github.com/nrfconnect/sdk-nrf/tree/v3.3.0)
- [Nordic MCUmgr Bluetooth OTA profile](https://github.com/nrfconnect/sdk-nrf/blob/v3.3.0/samples/common/mcumgr_bt_ota_dfu/Kconfig)
- [Zephyr SPI NOR driver in NCS 3.3.0](https://github.com/nrfconnect/sdk-zephyr/blob/ncs-v3.3.0/drivers/flash/spi_nor.c)
- [Zephyr flash map documentation](https://docs.zephyrproject.org/latest/services/storage/flash_map/flash_map.html)
- [Zephyr device management](https://docs.zephyrproject.org/latest/services/device_mgmt/index.html)
- [MCUboot documentation](https://docs.mcuboot.com/)
- [Glaz firmware examples](../README.md)
- [Glaz Modules](https://abluethinginthecloud.com/modules/)
- [Embedded firmware engineering by ABTC](https://abluethinginthecloud.com/services/firmware-development/)
- [Contact ABTC for development kits and technical support](https://abluethinginthecloud.com/contact-us/)

Copyright © 2026 A Blue Thing In The Cloud S.L.U. Source files retain their applicable [ABTC rights notice](../../LICENSES/LicenseRef-ABTC-Proprietary.txt). Nordic, Zephyr and MCUboot components retain their respective licences.

**When Technology Becomes Art**
