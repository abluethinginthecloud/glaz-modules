# Blinky

GLAZ Big Rev. B on the Arduino development kit, nRF Connect SDK 3.3.0.
The green user LED D101 connects to P1.00 at its cathode. It stays on for
500 ms and off for 500 ms. The CPU sleeps between changes.

The application leaves the nRF54L15 radio disabled. At GPIO initialization,
it drives nRF7002 BUCKEN (P1.06) and IOVDD control (P1.08) low and holds
DW3110 RSTn (P2.09) low. Both radio SPI buses are disabled. There is no
console or network traffic.

## Build and flash

From the repository root in an NCS 3.3.0 PowerShell terminal:

```powershell
$fw = (Resolve-Path ./fw).Path.Replace('\', '/')
west build -p always --no-sysbuild -b glaz_big@B/nrf54l15/cpuapp -d build/Blinky fw/examples/Blinky -- "-DBOARD_ROOT=$fw" "-DDTS_ROOT=$fw" "-DZEPHYR_EXTRA_MODULES=$fw"
west flash -d build/Blinky
```

Check D101 for one complete flash per second. For an emissions test,
verify the three control lines during power-up and steady operation.
The firmware controls them once GPIO initialization runs.
