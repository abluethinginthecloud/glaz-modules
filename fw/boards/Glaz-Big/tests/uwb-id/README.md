# Glaz BIG Rev B — DW3110 device ID smoke test

This is a non-transmitting first hardware diagnostic, not a ranging example. It uses the nRF54L15 hardware SPIM30 with the Rev B board Devicetree (SCK P0.00, MOSI P0.01, MISO P0.04, CS P0.02), an open-drain reset pulse (10 ms low, then release and 50 ms wait), and SPI mode 0. The sample reads at 2 MHz; the board declares an 8 MHz maximum for use after the transceiver has been properly initialized. No external UWB driver is needed. The short read header addresses register 0; four response bytes are decoded little-endian. The expected DW3110 identifier is `0xDECA0302`.

## Build in the nRF Connect SDK 3.3.0 terminal

From the repository root in PowerShell:

```powershell
$BoardRoot = (Resolve-Path .\fw).Path.Replace('\', '/')
west build -p always --no-sysbuild -b glaz_big@B/nrf54l15/cpuapp -d build/glaz-big/uwb-id fw/boards/Glaz-Big/tests/uwb-id -- -DBOARD_ROOT="$BoardRoot" -DDTS_ROOT="$BoardRoot"
```

Check the build result before flashing. In VS Code register the same board root and open this directory as an application, then select the custom Big board. Connect J-Link to a powered Rev B module on a compatible carrier. This test assumes the corrected MISO wiring. If the build succeeds:

```powershell
west flash -d build/glaz-big/uwb-id -r jlink
```

Open the J-Link RTT terminal and reset if necessary. Expected output (not a recorded result):

```text
Glaz BIG Rev B - DW3110 smoke test (SPIM30, 2 MHz)
DW3110 device ID: 0xDECA0302
DW3110 device ID: 0xDECA0302
DW3110 device ID: 0xDECA0302
DW3110 device ID: 0xDECA0302
DW3110 device ID: 0xDECA0302
PASS: DW3110 device ID matched five times
```

If the test does not pass, stop at the first failing gate. Preserve the exact build log and RTT output. Check resolved `zephyr.dts` for the six UWB pins, verify the approved power arrangement and reset release; if the read returns an unexpected ID, inspect CS, SCK, MOSI and MISO with a logic analyzer. Do not increase SPI speed or begin ranging until identification passes and the transceiver initialization sequence establishes the operating state required for the faster SPI rate.

The code configures the IRQ pin as input but does not validate interrupt operation. No UWB frames are transmitted. Use a separate test for IRQ and calibrated ranging. This initial source has not yet been compiled or run on a physical Big module.
