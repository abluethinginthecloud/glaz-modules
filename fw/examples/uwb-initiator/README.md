# Glaz BIG UWB Initiator — double-sided two-way ranging on Zephyr

<p align="center"><a href="https://abluethinginthecloud.com/modules/glaz-big/"><img src="../../../assets/glaz-big.webp" width="340" alt="Glaz BIG nRF54L15 and DW3110 UWB module"></a></p>

Initiate complete four-frame ranging exchanges, collect six actual hardware timestamps per range and publish the arithmetic mean of ten consecutive valid distances in metres and millimetres via SEGGER RTT. The acquisition target is 40 acquisitions/s and 4 averaged results/s.

The example is designed by **A Blue Thing In The Cloud (ABTC)** for nRF Connect SDK 3.3.0. It uses the [native DW3110 device driver](../../drivers/uwb/dw3110/README.md), a pinned public Qorvo silicon HAL, and the [shared four-frame protocol](../uwb-common/README.md). The applications do not enable Bluetooth, Wi-Fi or networking. The application overlay also disables the nRF7002 SPI instance and holds both Wi-Fi regulator enables low. The board remains available for multi-radio applications without modification.

## Compatibility

| Glaz wireless module | Support | Requirement |
| --- | :---: | --- |
| UltraCompact | No | No integrated DW3110 |
| Compact | No | No integrated DW3110 |
| BIG | Yes | Two modules or compatible carrier/dev kits, SWD and nominal 3.3 V |

Use a second BIG programmed with the [UWB responder example](../uwb-responder/README.md). The existing [BIG board guide](../../boards/Glaz-Big/README.md) describes the carrier and radio pins. Glaz BIG routes DW3110 MISO to P0.04. Engineering units wired with MISO on P2.06 require the carrier bridge described in the [bring-up guide](../bring-up-big/README.md). The overlay leaves the other bridge pad P2.06 as an undriven input. Do not drive the internal radio pins or SPI-mode straps on the carrier.

[Glaz family](https://abluethinginthecloud.com/modules/) · [Glaz BIG product page](https://abluethinginthecloud.com/modules/glaz-big/) · [ABTC](https://abluethinginthecloud.com/)

## 1. Build configuration

Use NCS **3.3.0** and its matching toolchain. Select `glaz_big/nrf54l15/cpuapp`, **no sysbuild**, no MCUboot and no carrier-specific shields. The application automatically loads the local firmware Zephyr module; it contains the driver and binding. In VS Code, keep the existing custom board root setting described in the [board setup guide](../../boards/README.md). Use absolute paths to `fw` for `BOARD_ROOT` and `DTS_ROOT` if required by the build interface.

From the repository root in an NCS terminal (PowerShell):

```powershell
$BoardRoot = (Resolve-Path .\fw).Path
west build -p always --no-sysbuild -b glaz_big@B/nrf54l15/cpuapp -d build/uwb-initiator fw/examples/uwb-initiator -- -DBOARD_ROOT="$BoardRoot" -DDTS_ROOT="$BoardRoot"
west flash -d build/uwb-initiator
```

On Linux/macOS, replace the first line with `BoardRoot="$(pwd)/fw"` and use `-DBOARD_ROOT="$BoardRoot" -DDTS_ROOT="$BoardRoot"` in the same build command.

Check the generated `zephyr/.config` and `zephyr/zephyr.dts`: `CONFIG_DW3110=y`, no enabled Bluetooth or Wi-Fi stack, and DW3110 on SPIM30. The application uses the existing code partition and does not change board flash layout. Program the example only onto a dedicated development unit; it is not an update to an existing product image.

## 2. Run the pair

1. Flash the responder to one BIG and start it first. Open J-Link RTT channel 0; it should identify the radio and wait for POLL.
2. Flash the initiator to a second BIG. Open its RTT console and reset the target if necessary. Keep both modules powered, initially 1–2 m apart with clear line of sight and antennas oriented consistently.
3. Observe ten-sample arithmetic means on the initiator and summaries of ten REPORT transmissions on the responder. The initiator schedules exchanges every 25 ms (target 40 Hz) with a 3 ms peer turnaround. Under successful timing conditions it publishes four means per second. Build and flash both roles.

Illustrative expected RTT output (not a hardware capture):

```text
Glaz BIG UWB initiator (UWB only; target 40 Hz, mean of 10)
UWB ready: ID=0xdeca0302 CH=5 850 kbit/s PLEN=1024 STS=off
Antenna delay TX=16385 RX=16385 DTU (calibration required)
TWR 12345681: mean=2.015 m (2015 mm) samples=10 elapsed=242 ms overruns=0 irq=40 info=0
TWR 1234568b: mean=2.009 m (2009 mm) samples=10 elapsed=250 ms overruns=0 irq=80 info=0
```

`elapsed` is the measured time since the previous batch result (or the start of the first batch after initialization/recovery). After the first batch, approximately 250 ms with no errors and a stable `overruns` counter indicates the 40 Hz acquisition target. `info=0` indicates a successful diagnostic read.

If no peer is present, the initiator prints `no valid range; batch discarded` and the failed phase, low status word and IRQ count. A responder without POLL stays listening. Loss of one frame aborts the current exchange and discards the incomplete mean, so only ten consecutive valid ranges contribute to a published result. The actual output rate can be lower than 4 Hz after errors or deadline overruns. No cached value is published. A radio configuration failure is retried up to three times with full reset; an unrecovered fault stops the application and reports it via RTT.

## 3. Configuration and calibration

Both roles use channel 5, 1024-symbol preamble, PAC32, code 9, DW 8-symbol SFD, 850 kbit/s and standard PHR, with STS/PDoA disabled. The driver uses 2 MHz SPI during initialization and up to 8 MHz after PLL lock. The short addresses are initiator `0x0001` and responder `0x0002`, PAN `0xB1A2`. These addresses and the TX/RX antenna delays can be set via `CONFIG_GLAZ_UWB_*` in each application. Address/PAN values must agree on both roles; antenna delays are calibrated independently for each physical module.

The supplied TX and RX antenna delays (16385 DTU) and TX RF register values are configurable reference settings. Calibrate antenna delays and select transmit settings appropriate to the application. See the [protocol documentation](../uwb-common/README.md#phy-and-calibration) for the equation and RF profile. This is a point-to-point demonstration without authenticated ranging or STS. It is not a safety-rated industrial positioning application.

## 4. Hardware acceptance tests

| Test | Expected evidence |
| --- | --- |
| Cold boot and reset | ID `0xDECA0302`; successful PLL/PGF setup; no false ready message |
| SPI | Valid probe at 2 MHz, valid ID after switch to 8 MHz; no SPI errors |
| Interrupts | IRQ edge counter advances during successful exchanges; timeout path still works |
| Lost peer | No distance when responder is off; automatic new exchange when it returns |
| Packet correlation | Wrong address/PAN/exchange rejected; no stale range |
| 40-bit counter wrap | Run beyond 17.2 s, preferably several minutes; no wrap discontinuities |
| Acquisition rate | Steady-state ten-sample summaries approximately every 250 ms; verify that the cumulative overrun count stays unchanged and no exchanges fail |
| Known distances | At least 100 averaged results at 1, 2, 5 and 10 m LOS; record absolute error distribution and missing results; instrument raw ranges separately when assessing individual sample accuracy |
| RF and calibration | Verify antennas and per-module antenna delays; characterize RF emissions and deployment accuracy before production use |

If initialization fails, inspect the reported phase (probe, IDLE_RC, initialization, PLL/PGF, normal SPI) and compare the earlier bring-up on the same board. If TX or RX fails, inspect status, IRQ activity, peer configuration and antenna orientation. Do not bypass PLL or RX calibration errors to obtain apparently plausible measurements.

## 5. Source and documentation

- `src/main.c`: initiator state machine.
- `../uwb-common/`: checked codec, independent-clock DS-TWR calculation and shared radio helper.
- `../../drivers/uwb/dw3110/`: native Zephyr driver.
- `../../third_party/qorvo-dw3xxx/`: exact pinned third-party HAL, licence notices and provenance.

Run `doxygen Doxyfile` from this example directory. HTML is generated under `docs/doxygen/html`. New ABTC source is documented for Doxygen and follows Zephyr-first, MISRA-C-oriented and BARR-C-oriented conventions; no formal compliance claim is made. Run the [portable host tests](../../tests/uwb/twr/README.md) for wire and mathematical validation.

**Hardware testing:** ABTC has exercised the DW3110 driver and initiator/responder ranging on physical Glaz BIG hardware with NCS 3.3.0. Wire-format, time-of-flight and arithmetic-mean host tests passed, including one million samples with GCC and Clang sanitizers. The configured acquisition period is 25 ms, with a ten-sample arithmetic mean. Use the RTT timing counters to measure the actual rate, and calibrate antenna delays for the intended installation. The RTT excerpt above shows the expected output format.

References: [Qorvo DW3110](https://www.qorvo.com/products/p/DW3110), [Zephyr SPI](https://docs.zephyrproject.org/latest/hardware/peripherals/spi.html), [nRF Connect SDK v3.3.0](https://github.com/nrfconnect/sdk-nrf/tree/v3.3.0).

Copyright © 2026 A Blue Thing In The Cloud S.L.U. Original ABTC sources retain the [repository rights notice](../../LICENSES/LicenseRef-ABTC-Proprietary.txt). Third-party software retains its respective licences.

**When Technology Becomes Art**
