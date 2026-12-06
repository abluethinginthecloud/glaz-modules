# Glaz BIG Bring-up — BLE, Wi-Fi 6 and DW3110 UWB

<p align="center"><a href="https://abluethinginthecloud.com/modules/glaz-big/"><img src="../../../assets/glaz-big.webp" width="340" alt="Glaz BIG module integrating nRF54L15, nRF7002 and DW3110"></a></p>

<p align="center"><strong>Three wireless interfaces. One straightforward hardware test.</strong><br>A practical embedded firmware example by A Blue Thing In The Cloud (ABTC), Valencia, Spain.</p>

[Glaz BIG product information and datasheet](https://abluethinginthecloud.com/modules/glaz-big/) · [Glaz board setup](../../boards/README.md) · [Glaz BIG hardware and pinout](../../boards/Glaz-Big/README.md)

**Company:** [A Blue Thing In The Cloud (ABTC)](https://abluethinginthecloud.com/) · **Contact:** [Javier Longares Abaiz](mailto:j.longares@abluethinginthecloud.com)

## Overview

This is the first integrated bring-up application for Glaz BIG Rev B. It identifies the Qorvo DW3110 via its dedicated hardware SPI controller, advertises a connectable Bluetooth LE peripheral and scans nearby Wi-Fi access points using the Nordic nRF7002. The output is available entirely over SEGGER RTT.

The example deliberately needs no Wi-Fi credentials, IP connection, UWB ranging peer, carrier LED, external flash, UART, MCUboot or application-specific Bluetooth service. Each test reports its own outcome; a UWB or BLE startup failure does not prevent the remaining tests.

| Item | Implementation |
| --- | --- |
| Board | `glaz_big@B/nrf54l15/cpuapp` |
| SDK | nRF Connect SDK v3.3.0 |
| Build | Sysbuild, nRF70 scan-only, no MCUboot |
| UWB | SPIM30, mode 0, 2 MHz, five read-only device ID checks |
| Wi-Fi | SPIM00, nRF7002, passive scan of supported 2.4 / 5 GHz channels |
| BLE | Connectable advertising, one connection, automatic restart on disconnect |
| Output | SEGGER RTT via J-Link |

## Glaz module compatibility

| Glaz wireless module | Compatibility |
| --- | :---: |
| [Glaz UltraCompact](https://abluethinginthecloud.com/modules/glaz-ultracompact/) | No |
| [Glaz Compact](https://abluethinginthecloud.com/modules/glaz-compact/) | No |
| [Glaz BIG](https://abluethinginthecloud.com/modules/glaz-big/) | Yes — Rev B target |

The application requires all three integrated radios. The corrected Rev B design routes DW3110 MISO to P0.04. Rev A preproduction units require the documented carrier bridge between module pads 15 and 31 (Arduino carrier A41 pins 5 and 14, or mikroBUS J81 pins 4 and 12 on that specific carrier). In the bridged unit P2.06 must not be used by any other peripheral or shield; the application explicitly disconnects its GPIO driver. Rev B does not require the bridge. The final Rev B PCB remains to be validated. An initial development-unit test confirmed five consistent DW3110 ID reads; the exact physical rework configuration was not recorded in the supplied test log.

## How it works

```mermaid
flowchart TD
    A["Reset / RTT banner"] --> B["DW3110 reset + five SPI ID reads"]
    B --> C["Start connectable BLE advertising"]
    C --> D["Request passive Wi-Fi scan"]
    D --> E["Print numbered access-point results"]
    E --> F["Print scan completion"]
    F --> G["Wait 15 seconds"]
    G --> D
    C --> H["BLE client connects: RTT event"]
    H --> I["BLE client disconnects: RTT event"]
    I --> J["Restart advertising after connection recycled"]
    J --> H
```

The BLE callbacks run while Wi-Fi scans are in progress. UWB identification is performed at startup; it does not transmit or demonstrate ranging. The Wi-Fi scan has no association or raw-frame capture. Each result includes SSID, band, channel and RSSI; hidden SSIDs are marked explicitly, and non-printable SSID bytes are rendered as question marks. Multiple access points can advertise the same SSID. A successful scan with no results is not proof of RF reception.

### Hardware resource allocation

| Radio interface | Signal assignments |
| --- | --- |
| nRF7002 (SPIM00) | SCK P2.01, MOSI P2.02, MISO P2.04, CS P2.05 |
| nRF7002 control | IOVDD P1.08, BUCKEN P1.06, IRQ P1.14 |
| BLE/Wi-Fi coexistence | REQ P1.05, STATUS0 P1.07, GRANT P1.04, SW_CTRL1 P1.15 |
| DW3110 (SPIM30) | SCK P0.00, MOSI P0.01, MISO P0.04, CS P0.02 |
| DW3110 control | RESET P2.09 (active low, release to input), IRQ P0.03 |
| Free carrier GPIO | P2.06 (pad 31 on Rev B; unused/disconnected in this example) |

The application uses the existing BIG board's Devicetree and pinctrl rather than redefining either bus. The board retains the Nordic coexistence routing, but hardware coexistence arbitration is deliberately disabled in this application (`CONFIG_NRF70_SR_COEX=n`, `CONFIG_MPSL_CX=n`) to validate independent simultaneous BLE and Wi-Fi operation using separate antennas. Applications may opt in to hardware arbitration and must validate the chosen configuration for their own RF requirements. Disabling arbitration does not eliminate potential mutual RF interference in the 2.4 GHz band. The nRF7002 stays at the board's 8 MHz development setting, and the UWB device uses 2 MHz for identification only.

The Wi-Fi driver uses a random locally administered MAC for this laboratory application, so unprogrammed nRF7002 OTP is not an obstacle. A production product should instead use its allocated MAC address. The scan is passive, with the SDK's world regulatory domain; adapt the operating domain for a product. The example uses an application-only overlay to make all 256 KiB SRAM available to CPUAPP, following the memory allocation approach of Nordic's nRF54L15 Wi-Fi snippet. It does not run CPUFLPR firmware and does not change the board's RRAM partition layout.

## 1. Requirements

- Glaz BIG Rev B (or the explicitly bridged Rev A development unit) and regulated 3.3 V carrier with SWD access.
- nRF Connect SDK 3.3.0 and matching toolchain.
- VS Code with nRF Connect extension pack, SEGGER J-Link and RTT terminal.
- nRF Connect for Mobile or another BLE client; nearby known Wi-Fi access points.

## 2. Obtain the board and application

Clone the repository or update your existing checkout containing the Glaz BIG board and this example.

```powershell
cd C:\Glaz\glaz-modules
git status --short
git fetch origin
```

For a fresh checkout use `git clone https://github.com/abluethinginthecloud/glaz-modules.git`. If evaluating the example before its integration into the default branch, select the development ref containing this directory. Check for local changes before switching branches.

In VS Code, open **File → Preferences → Settings**, search for `nrf-connect.boardRoots`, and add `C:/Glaz/glaz-modules/fw`. See the [common board guide](../../boards/README.md).

## 3. Build the application

In the nRF Connect extension add the application directory `C:/Glaz/glaz-modules/fw/examples/bring-up-big`. Select **Add Build Configuration** and use:

| Setting | Value |
| --- | --- |
| SDK/toolchain | NCS 3.3.0 |
| Board | `glaz_big/nrf54l15/cpuapp`, revision B |
| Sysbuild | Enabled |
| Build directory | `build/bring-up-big` or another dedicated directory |
| Extra CMake arguments | `-DBOARD_ROOT=C:/Glaz/glaz-modules/fw` and `-DDTS_ROOT=C:/Glaz/glaz-modules/fw` |

Do not add an external nRF7002 shield. Use a pristine first build. Alternatively, in an NCS 3.3.0 SDK terminal, run from the repository root:

```powershell
$BoardRoot = (Resolve-Path .\fw).Path.Replace('\', '/')
west build -p always --sysbuild -b glaz_big@B/nrf54l15/cpuapp -d build/bring-up-big fw/examples/bring-up-big -- -DBOARD_ROOT="$BoardRoot" -DDTS_ROOT="$BoardRoot"
```

Linux/macOS equivalent:

```bash
BOARD_ROOT="$(pwd)/fw"
west build -p always --sysbuild -b glaz_big@B/nrf54l15/cpuapp \
  -d build/bring-up-big fw/examples/bring-up-big -- \
  -DBOARD_ROOT="$BOARD_ROOT" -DDTS_ROOT="$BOARD_ROOT"
```

Inspect the generated application `zephyr.dts`, `.config`, and memory report in the application image directory under the sysbuild output. Confirm `spi00` and `spi30`, DW3110 MISO P0.04, no conflicting serial instance, `CONFIG_NRF70_SCAN_ONLY=y`, Bluetooth and the RTT backend. Check that CPUAPP SRAM does not overlap another image.

## 4. Flash and test

Connect J-Link to a powered carrier via SWD and choose **Flash** in VS Code, or use:

```powershell
west flash -d build/bring-up-big
```

Open the J-Link RTT terminal (channel 0), then reset the module. Scan for **Glaz BIG Bring-up** in nRF Connect for Mobile, connect, disconnect and reconnect. Leave a connection active during at least one complete Wi-Fi scan.

Illustrative RTT output (not a captured test log):

```text
Glaz BIG Rev B - radio bring-up
A Blue Thing In The Cloud
When Technology Becomes Art
UWB: read 1/5: 0xDECA0302
UWB: read 2/5: 0xDECA0302
UWB: read 3/5: 0xDECA0302
UWB: read 4/5: 0xDECA0302
UWB: read 5/5: 0xDECA0302
UWB: PASS - Qorvo DW3110 detected (0xDECA0302)
BLE: advertising (connectable): Glaz BIG Bring-up
Wi-Fi: starting nRF7002 scan (2.4 / 5 GHz, passive)
Wi-Fi [1]: SSID="Lab-2G" band=2.4 GHz channel=6 RSSI=-43 dBm
BLE: client connected
Wi-Fi [2]: SSID="Lab-5G" band=5 GHz channel=36 RSSI=-61 dBm
Wi-Fi: scan completed - 2 access point(s)
BLE: client disconnected (reason 0x13)
BLE: advertising (connectable): Glaz BIG Bring-up
```

Results vary with the environment, regulatory domain and scan timing. The next scan starts 15 seconds after the previous completion; a timeout or failed request stops the Wi-Fi scan loop without stopping BLE.

## 5. Acceptance tests and troubleshooting

| Test | Expected observation |
| --- | --- |
| Build and flash | Pristine sysbuild succeeds, module prints RTT banner |
| UWB SPI | Five consecutive `0xDECA0302` reads and identification PASS |
| Wi-Fi scan | Known nearby access points appear with channel and RSSI; scan-complete event |
| BLE advertising | The phone discovers Glaz BIG Bring-up and can connect |
| BLE events | RTT logs connection and disconnection; advertising resumes and reconnect succeeds |
| Concurrent operation | BLE remains connected while a Wi-Fi scan completes |
| Independent failures | An incorrect DW3110 ID is reported without preventing BLE and Wi-Fi attempts |

If UWB returns an incorrect ID, check the physical revision/bridge, reset, SPI signals and power. If Wi-Fi has no results, check the known nearby AP, power, generated nRF7002 DTS, scan-only mode and regulatory settings. If BLE does not advertise or reconnect, check its RTT error and Bluetooth permissions. If hardware coexistence arbitration has been enabled by a custom application, also check the COEX grant signal and its configuration. For missing RTT, verify J-Link, channel 0, and reset after attaching. No external-flash wiring is required.

**Bench evidence (6 December 2026):** NCS 3.3.0 (`ba167d9f3db4`), Zephyr 4.3.99 (`fd9204a02d52`). The application built and booted; the nRF7002 bus reported 8 MHz. All five DW3110 reads returned `0xDECA0302`. Repeated passive Wi-Fi scans returned 4–9 access points across 2.4 and 5 GHz. With hardware coexistence arbitration disabled on both radios, BLE remained connected across four consecutive completed Wi-Fi scans before intentional disconnection. Repeated connections, remote-user disconnections (`0x13`) and advertising restarts were verified, including connections during a scan. No involuntary disconnections were observed in the supplied final run. L2CAP unknown-channel warnings were observed but did not prevent successful connection, scanning or reconnection. No Wi-Fi association or UWB TX/RX, IRQ or ranging test is claimed.

The SPI initializer uses the non-deprecated two-argument API, with unchanged CS timing defaults and 2 MHz identification rate. The tested firmware used commit `3808f3e` with the local coexistence configuration changes now included in this example. The final Rev B PCB, linker memory report, hardware-arbitrated coexistence and full UWB RF qualification remain pending.

## Source quality and Doxygen API documentation

The example uses a standalone CMake application, explicit return-code checks, bounded SSID handling, static callbacks, and Doxygen comments. It follows the repository's MISRA-C-friendly conventions; it has not been formally assessed for MISRA compliance.

```text
bring-up-big/
  CMakeLists.txt
  Doxyfile
  VERSION
  app.overlay
  prj.conf
  sysbuild.conf
  sample.yaml
  src/main.c
  README.md
```

From this example's directory run `doxygen Doxyfile` and open `docs/doxygen/html/index.html`. Build output and generated documentation are excluded from Git.

## References and support

- [Glaz BIG board definition](../../boards/Glaz-Big/README.md)
- [NCS 3.3.0 official Wi-Fi scan reference](https://github.com/nrfconnect/sdk-nrf/tree/v3.3.0/samples/wifi/scan)
- [Nordic nRF54L15 Wi-Fi snippet](https://github.com/nrfconnect/sdk-nrf/tree/v3.3.0/snippets/nrf70-wifi)
- [Contact ABTC for development kits and engineering support](https://abluethinginthecloud.com/contact-us/)

Copyright © 2026 A Blue Thing In The Cloud S.L.U. Source files retain their applicable [ABTC rights notice](../../LICENSES/LicenseRef-ABTC-Proprietary.txt). Nordic, Qorvo and Zephyr dependencies retain their respective licences.

**When Technology Becomes Art**
