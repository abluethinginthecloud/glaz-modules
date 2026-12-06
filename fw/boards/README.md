# Glaz modules — Zephyr RTOS and nRF Connect SDK board support

<p align="center"><a href="https://abluethinginthecloud.com/modules/"><img src="../../assets/glaz-module-family.jpg" width="850" alt="Glaz wireless module family by A Blue Thing In The Cloud: nRF54L15, Bluetooth Low Energy, Wi-Fi 6 and UWB"></a></p>

This directory contains the official out-of-tree Zephyr board definitions for the Glaz wireless module family, developed by [A Blue Thing In The Cloud (ABTC)](https://abluethinginthecloud.com/) in Valencia, Spain. Select the actual module as a board target, rather than a Nordic evaluation board with a different pinout. The board definition describes the module hardware; your application supplies the product-specific peripherals, networking, security and application logic.

## Available board targets

| Module | Zephyr board target | Hardware revision | Support |
| --- | --- | --- | --- |
| [Glaz Compact](Glaz-Compact/README.md) | `glaz_compact/nrf54l15/cpuapp` | D (default) | Board definition included |
| [Glaz UltraCompact](https://abluethinginthecloud.com/modules/glaz-ultracompact/) | — | — | Not included in this release |
| [Glaz BIG](Glaz-Big/README.md) | `glaz_big/nrf54l15/cpuapp` | B (default) | Board definition and combined radio bring-up; development-hardware tests passed |

The explicit revision selectors are `glaz_compact@D/nrf54l15/cpuapp` and `glaz_big@B/nrf54l15/cpuapp`. The unqualified targets use revisions D and B respectively. For BIG, begin with the [combined radio bring-up](../examples/bring-up-big/README.md). For pure UWB ranging, use the [initiator](../examples/uwb-initiator/README.md) and [responder](../examples/uwb-responder/README.md) as separate single-image builds (no sysbuild) with two modules; the Compact-specific commands below can be adapted by selecting the Big board and a separate build directory. Do not select another board or assume that a different hardware revision is electrically identical.

## 1. Install the development environment

Use **nRF Connect SDK (NCS) v3.3.0** and its matching managed toolchain. This board support originates from an NCS 3.3.0 integration. Other releases and standalone upstream Zephyr are not qualified by this publication; the nRF7002 Wi-Fi and radio-coexistence integration in particular depend on the Nordic SDK.

1. Install [Visual Studio Code](https://code.visualstudio.com/).
2. Install the [nRF Connect for VS Code extension pack](https://marketplace.visualstudio.com/items?itemName=nordic-semiconductor.nrf-connect-extension-pack).
3. In the nRF Connect extension, install/select nRF Connect SDK 3.3.0 and its matching toolchain. Follow the [Nordic installation and extension guide](https://docs.nordicsemi.com/r/bundle/nrf-connect-vscode).
4. Install or update SEGGER J-Link software and the Nordic programming tools required by your selected runner.
5. Obtain the correct Glaz Compact revision D or Glaz BIG revision B module and suitable development kit or correctly designed carrier, with access to SWD and an approved power supply.

Do not mix tools from unrelated SDK versions. Open the extension's SDK/toolchain terminal and check `west --version`, `cmake --version` and `ninja --version`.

## 2. Obtain the board files

Clone the Glaz repository (once accessible to your GitHub account):

```powershell
git clone https://github.com/abluethinginthecloud/glaz-modules.git
cd glaz-modules
```

The relevant directory structure is:

```text
glaz-modules/
  README.md
  fw/
    boards/
      README.md
      Glaz-Compact/
        README.md
        pinout.svg
        board.yml
        board.cmake
        Kconfig.glaz_compact
        Kconfig.defconfig
        glaz_compact_nrf54l15_cpuapp.dts
        glaz_compact_nrf54l15-pinctrl.dtsi
        glaz_compact_nrf54l15_cpuapp_defconfig
        glaz_compact_nrf54l15_cpuapp.yaml
    dts/
      bindings/
        vendor-prefixes.txt
    LICENSES/
      LicenseRef-ABTC-Proprietary.txt
```

**Board root = the absolute path to `glaz-modules/fw`.** It is the directory containing `boards/`, not the `boards` directory itself, nor the individual Glaz-Compact folder. `DTS_ROOT` is also `glaz-modules/fw`, so the ABTC vendor prefix is available during Devicetree processing. No installation into the SDK, copying into Nordic's board directories, or ABTC middleware is needed to discover this board.

## 3. Register the Glaz board root in VS Code

Open your application or workspace in VS Code. For an existing product application, open its actual source directory (the directory with `CMakeLists.txt` and `prj.conf`); the Glaz repository is a separate board-definition root, not an application to build.

In VS Code:

1. Go to **File → Preferences → Settings** (or press **Ctrl+,** on Windows/Linux).
2. Select **Extensions → nRF Connect → Board Roots**, or search for `nrf-connect.boardRoots`.
3. Select **Add Item** and enter the absolute path to the `fw` folder, for example `C:/work/glaz-modules/fw`.
4. Alternatively, open workspace settings JSON and append the path to the existing list (do not discard other board roots):

```json
{
  "nrf-connect.boardRoots": [
    "C:/work/glaz-modules/fw"
  ]
}
```

On Linux/macOS, substitute your absolute path (e.g. `/home/developer/glaz-modules/fw`). Use forward slashes in CMake arguments on Windows. The extension uses this setting both to find custom boards and to provide `BOARD_ROOT` to CMake. See [Nordic: Finding new boards](https://docs.nordicsemi.com/r/bundle/nrf-connect-vscode/page/guides/bd_boards_devices.html/finding-new-boards).

## 4. Select Glaz Compact and build

Start with an official SDK application such as Zephyr's `samples/hello_world` (do not use Blinky as the first test: the bare module does not define an LED).

1. In the nRF Connect extension, add/open the existing application `<NCS_ROOT>/zephyr/samples/hello_world`.
2. Under that application, select **Add Build Configuration**.
3. Choose SDK/toolchain v3.3.0.
4. In the board selector, select the **Custom** board list and search for `glaz_compact` or `A Blue Thing In The Cloud Glaz Compact`. Select `glaz_compact/nrf54l15/cpuapp`; use revision D if prompted.
5. Set a unique build directory, e.g. `build_glaz_compact_hello`.
6. For Hello World, select **no sysbuild**. Select the `rtt-console` snippet if the UI offers a snippet selection, or add it as `-DSNIPPET=rtt-console` in Extra CMake arguments.
7. In **Extra CMake arguments**, add these paths (replace the example path with yours):

```text
-DBOARD_ROOT=C:/work/glaz-modules/fw
-DDTS_ROOT=C:/work/glaz-modules/fw
```

8. Generate and build the configuration. Use a pristine build for the first configuration and whenever the board, SDK, overlays, application or sysbuild mode changes.

The extension's exact control labels can vary by version. The key inputs are the correct board target, board root, DTS root, selected SDK and application configuration. The module does not impose a UART, LED or button mapping: a carrier board can define those in the application's overlay.

## 5. Reproduce the build from the SDK terminal

The following PowerShell commands start from the cloned repository root. Set the SDK directory to your installation (not the toolchain directory):

```powershell
$BoardRoot = (Resolve-Path .\fw).Path.Replace('\', '/')
$NcsRoot = 'C:/ncs/v3.3.0'
west boards --board-root "$BoardRoot" | Select-String 'glaz_compact'
west build -p always --no-sysbuild -b glaz_compact/nrf54l15/cpuapp -d build/glaz-compact/hello "$NcsRoot/zephyr/samples/hello_world" -S rtt-console -- -DBOARD_ROOT="$BoardRoot" -DDTS_ROOT="$BoardRoot"
```

On Linux/macOS, the equivalent from the repository root is:

```bash
BOARD_ROOT="$(pwd)/fw"
NCS_ROOT="$HOME/ncs/v3.3.0"
west boards --board-root "$BOARD_ROOT" | grep glaz_compact
west build -p always --no-sysbuild -b glaz_compact/nrf54l15/cpuapp \
  -d build/glaz-compact/hello "$NCS_ROOT/zephyr/samples/hello_world" \
  -S rtt-console -- -DBOARD_ROOT="$BOARD_ROOT" -DDTS_ROOT="$BOARD_ROOT"
```

These commands require a configured NCS SDK terminal and a valid west workspace. If needed, run the build from the SDK workspace with absolute board-root, application and build-directory paths. A Hello World application can use the SDK RTT snippet without any carrier-specific UART.

## 6. Program and observe the module

Use a development kit or carrier with the correct electrical connections, as detailed in [Glaz Compact hardware integration](Glaz-Compact/README.md). Connect GND, SWDIO, SWDCLK and the target reference voltage to a compatible probe. Connect nRESET if your probe/carrier requires it. Power the target using the approved supply; a debugger reference-voltage input is not a power supply.

In the nRF Connect extension select the connected debug probe, select the build configuration and choose **Flash**. Open an RTT terminal (SEGGER J-Link RTT or the installed nRF Connect terminal tools), then reset the target if necessary. Hello World should print a message identifying the board when the application is running with RTT console configured.

CLI alternative:

```powershell
west flash -d build/glaz-compact/hello
```

The board declares Nordic nrfutil, nrfjprog and J-Link runners. Use an installed compatible runner; for J-Link explicitly use `west flash -d build/glaz-compact/hello -r jlink`. Do not erase or recover an existing device unless you intentionally want to remove its firmware and stored data. A protected or product-configured device may require a different approved programming procedure.

## 7. Build Bluetooth and Wi-Fi applications

| Application type | Example in the SDK | Build composition |
| --- | --- | --- |
| CPU / RTT smoke test | `zephyr/samples/hello_world` | Single image, no sysbuild |
| BLE advertising | `zephyr/samples/bluetooth/beacon` | Single image, no sysbuild |
| Wi-Fi scanning | `nrf/samples/wifi/scan` | Sysbuild, nRF70 scan-only mode |

For Bluetooth, select the correct target in a separate build configuration, enable Bluetooth in the application and use a BLE scanner such as nRF Connect for Mobile. The application must configure an appropriate logging backend and advertising behavior.

For Wi-Fi, Glaz Compact already includes an enabled nRF7002 SPI Devicetree node. **Do not add an nRF7002 EK shield** merely to make Wi-Fi appear: the module's radio is already described. Use a sysbuild configuration and the nRF70 firmware mode required by the application. In NCS 3.3.0, Nordic's scan sample already selects `SB_CONFIG_WIFI_NRF70=y` and `SB_CONFIG_WIFI_NRF70_SCAN_ONLY=y` in its `sysbuild.conf`. For full Wi-Fi networking use a compatible NCS application and select system firmware mode rather than scan-only; ensure sufficient RAM and flash for the chosen features.

Illustrative build of the NCS 3.3.0 scan sample from the clone root, using the variables above:

```powershell
west build -p always --sysbuild -b glaz_compact/nrf54l15/cpuapp -d build/glaz-compact/wifi-scan "$NcsRoot/nrf/samples/wifi/scan" -S rtt-console -- -DBOARD_ROOT="$BoardRoot" -DDTS_ROOT="$BoardRoot"
```

Check the configured application country/regulatory domain and local operating restrictions before enabling the radio. For additional logging, select `CONFIG_LOG_BACKEND_RTT=y` when `CONFIG_LOG=y`, and disable UART logging/console if no UART is defined. The SDK sample may require a configuration fragment appropriate to your logging, MAC-address and regulatory requirements. Use the complete sysbuild flash procedure for the generated image composition; do not assume there is always a separate firmware child image when firmware patches are linked into the host.

These first-integration examples are based on the pinned SDK, not a claim that each official sample has been built and run on this particular exported board package.

## 8. Integrate your own Zephyr application

The application can append the roots before `find_package(Zephyr ...)` in its CMakeLists.txt for direct builds, or supply them at configuration time as shown above. Passing the roots to the outer build (VS Code configuration or west) is recommended for sysbuild. Keep your carrier-specific Devicetree overlays in your application's repository and the Glaz module board definitions unchanged.

Typical build artifacts are `zephyr/.config`, `zephyr/zephyr.dts`, `zephyr/zephyr.map`, `zephyr/zephyr.elf` and `zephyr/zephyr.hex` under the application image build directory. In sysbuild, inspect the application image subdirectory. Verify that the generated Devicetree and configuration describe the board and resources you intend to use.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| Glaz board not listed | Register the absolute `fw` path in `nrf-connect.boardRoots`; use the managed SDK, refresh the build configuration. |
| Board not found during CMake | Set `BOARD_ROOT` to `fw`, not `fw/boards`; run a pristine build. |
| Unknown ABTC vendor prefix | Supply `DTS_ROOT` pointing to `fw`. |
| No UART output | Bare Glaz Compact does not choose a UART. Use RTT or define a carrier UART overlay. |
| Blinky reports no LED alias | The module has no declared user LED; add a carrier-specific `led0` only if a real LED is connected. |
| Wi-Fi does not initialize | Confirm revision D, driver/sysbuild mode, generated nRF7002 node, approved supply, antenna arrangement, regulatory settings and SDK version. |
| Multiple peripherals conflict | Do not reuse the internal Wi-Fi bus or driver-owned pins. Check actual SoC peripheral-instance and pin restrictions. |
| Debugger cannot connect | Verify SWD wiring, target reference voltage, ground, target power and the selected probe. |

## Documentation and support

- [Glaz Compact hardware integration and pinout](Glaz-Compact/README.md)
- [Glaz Compact product page](https://abluethinginthecloud.com/modules/glaz-compact/)
- [Glaz module family](https://abluethinginthecloud.com/modules/)
- [Nordic nRF Connect for VS Code](https://docs.nordicsemi.com/r/bundle/nrf-connect-vscode)
- [NCS 3.3.0 source and samples](https://github.com/nrfconnect/sdk-nrf/tree/v3.3.0)
- [Zephyr board porting guide](https://docs.zephyrproject.org/latest/hardware/porting/board_porting.html)
- [Contact ABTC for development kits, firmware support and integration](https://abluethinginthecloud.com/contact-us/)

Copyright © 2026 A Blue Thing In The Cloud S.L.U. The board source retains its [ABTC proprietary rights notice](../LICENSES/LicenseRef-ABTC-Proprietary.txt). Contact ABTC for permission and applicable usage terms. Nordic, Zephyr and third-party SDK components retain their own licences. No hardware design, manufacturing data or private middleware is distributed here.
