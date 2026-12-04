# Glaz Compact — nRF54L15 + nRF7002 board for Zephyr RTOS

<p align="center"><a href="https://abluethinginthecloud.com/modules/glaz-compact/"><img src="../../../assets/glaz-compact.webp" width="340" alt="Glaz Compact Bluetooth Low Energy and dual-band Wi-Fi 6 wireless module by A Blue Thing In The Cloud"></a></p>

**Glaz Compact** is a 19.5 × 35.5 mm embedded wireless module designed by [A Blue Thing In The Cloud (ABTC)](https://abluethinginthecloud.com/). It integrates the Nordic nRF54L15 wireless microcontroller (Bluetooth Low Energy and Bluetooth Channel Sounding-capable platform) and the Nordic nRF7002 dual-band Wi-Fi 6 companion IC. The module is intended for integration into OEM products such as industrial sensors, connected instruments, embedded controllers and portable electronics.

This guide describes **hardware revision D**, the exposed electrical interface and the corresponding out-of-tree Zephyr board definition. It deliberately documents the interface needed to use Glaz Compact rather than the module's internal circuit implementation. The module is not a complete development kit; the carrier supplies the appropriate power, external peripherals and programming connection.

| Item | Value |
| --- | --- |
| Board selector | `glaz_compact/nrf54l15/cpuapp` |
| Explicit revision | `glaz_compact@D/nrf54l15/cpuapp` |
| SDK baseline | nRF Connect SDK 3.3.0 |
| Application processor | Nordic nRF54L15, Arm Cortex-M33 |
| Wi-Fi companion | Nordic nRF7002, 2.4 GHz and 5 GHz |
| Bluetooth | nRF54L15 integrated radio |
| UWB | Not present on Glaz Compact |
| Debug | SWD with compatible external debug probe |
| Development kits | [Contact ABTC](https://abluethinginthecloud.com/contact-us/) |

[**Product information**](https://abluethinginthecloud.com/modules/glaz-compact/) · [**VS Code and build instructions**](../README.md) · [**Contact engineering**](https://abluethinginthecloud.com/contact-us/)

## 1. Module pinout — external castellated pads

The pinout below was derived from the electrical nets of the rev D PCB and cross-checked against the board definition for internal radio ownership. View the module from the **component/shield side**, with the **antenna end at the top**. The two pad banks are designated L (left, J311) and R (right, J312) in this guide. Each bank has its own numbering from 1 to 17. They are **not a single sequential 1–34 numbering scheme**.

<p align="center"><img src="pinout.svg" width="850" alt="Glaz Compact rev D top view external pad map: left bank L17 through L1, right bank R1 through R17, GPIO, power, ground and SWD pins"></p>

The following table follows the same top-to-bottom physical orientation. L17/R1 are nearest the antenna end. The L/R designators are integration-guide identifiers, corresponding to the two independent pad banks in the module design. Confirm orientation with the official carrier/footprint documentation supplied for your hardware revision before PCB layout.

| Left pad | Signal | Right pad | Signal |
| :---: | :--- | :---: | :--- |
| L17 | `VCC` | R1 | `GND` |
| L16 | `VCC` | R2 | `NC` |
| L15 | `P1.09` | R3 | `NC` |
| L14 | `P1.12` | R4 | `VBAT` |
| L13 | `GND` | R5 | `VCC` |
| L12 | `P1.02` | R6 | `P1.00` |
| L11 | `P2.07` | R7 | `P1.03` |
| L10 | `VCC` | R8 | `P1.01` |
| L9 | `P2.10` | R9 | `GND` |
| L8 | `SWDCLK` | R10 | `GND` |
| L7 | `SWDIO` | R11 | `P2.06` |
| L6 | `nRESET` | R12 | `P2.09` |
| L5 | `P0.01` | R13 | `P2.08` |
| L4 | `P0.02` | R14 | `VCC` |
| L3 | `P0.03` | R15 | `P0.04` |
| L2 | `P0.00` | R16 | `P1.13` |
| L1 | `GND` | R17 | `P1.10` |

### Power, ground and non-connected pads

| Signal | External pads | Integration role |
| --- | --- | --- |
| GND | L1, L13; R1, R9, R10 | Common electrical reference; connect all designated ground pads according to the approved carrier design. |
| VCC | L10, L16, L17; R5, R14 | Module supply interface for the MCU/logic power domain. All pads with this designation belong to the same VCC net. |
| VBAT | R4 | Wi-Fi supply interface. In the standard rev D design it is connected to VCC; confirm the supplied assembly configuration. |
| NC | R2, R3 | No connection in rev D; leave unconnected and do not use as routing tie points. |

Use the ABTC-approved supply arrangement and operating limits for your module revision and kit. A regulated nominal 3.3 V supply is the intended starting point for the combined nRF54L15/nRF7002 platform; confirm the actual supplied module/carrier configuration before applying power. Do not assume VCC and VBAT are independent isolated inputs or drive them from unrelated supplies. Do not apply 5 V to a supply or GPIO unless ABTC explicitly specifies that interface as compatible. The correct voltage limits, current budget, startup behavior and power routing must be established before applying power. Wi-Fi can draw substantially more instantaneous current than a BLE-only application.

Keep the antenna end clear of metal, ground copper and enclosure structures as specified in the integration documentation. Do not infer mechanical land-pattern dimensions or antenna clearance from the functional illustration; obtain the approved module footprint and RF integration guidance from ABTC. The module pinout is not a manufacturing drawing.

### Programming and debugging signals

| External pad | Signal | Function |
| --- | --- | --- |
| L6 | nRESET | Target reset; observe the nRF54L15 reset interface and approved carrier circuit. |
| L7 | SWDIO | Serial Wire Debug data. |
| L8 | SWDCLK | Serial Wire Debug clock. |
| Ground pads | GND | Debug probe ground reference. |
| VCC pads | VCC | Target voltage reference as appropriate for the probe/carrier; do not treat the probe reference input as a supply output. |

Use a compatible SWD probe such as SEGGER J-Link. If a debug probe offers a power output, enable it only if the approved carrier power design permits it. The Zephyr board configuration provides the nRF54L15 M33 J-Link target and Nordic runner support. Preserve access to SWD for development, diagnostics and controlled manufacturing programming.

### Exposed GPIOs and alternate functions

The GPIO designations follow Nordic port/pin notation. For example, P1.13 is port 1, pin 13, represented by `<&gpio1 13 ...>` in Zephyr. The module does not assign application peripherals or application pin directions by default.

| GPIO group | Exposed GPIOs | Integration considerations |
| --- | --- | --- |
| Port 0 | P0.00, P0.01, P0.02, P0.03, P0.04 | Check the SoC's peripheral and port restrictions, drive capabilities and low-frequency domain behavior. |
| Port 1 | P1.00, P1.01, P1.02, P1.03, P1.09, P1.10, P1.12, P1.13 | Some pins support alternate functions (e.g. low-frequency clock, NFC, analog inputs or radio-related interfaces). Check the Nordic pin-function table and software configuration; do not assume every pin has every peripheral function. |
| Port 2 | P2.06, P2.07, P2.08, P2.09, P2.10 | These pins also have trace-related alternate functions. Do not use the same pin for trace and application I/O simultaneously. |

P1.02 and P1.03 have NFC alternate functions on the SoC. Confirm the intended NFC/GPIO configuration before using them as general-purpose I/O. P1.00 and P1.01 have low-frequency crystal alternate functions; select the appropriate clock configuration for the actual product before allocating them to other functions. Pins with analog-input capability must meet the SoC's analog input limits. Refer to the [Nordic nRF54L15 documentation](https://www.nordicsemi.com/Products/nRF54L15) for the applicable electrical and peripheral constraints.

Not all nRF54L15 GPIOs are exposed. A pin that exists in the SoC Devicetree is not necessarily accessible on the Glaz module. Configure only verified exposed pins for carrier peripherals. The complete set of exposed application GPIOs is the set listed above.

## 2. Internal Wi-Fi interface and software ownership

The nRF7002 is already connected to the nRF54L15 inside Glaz Compact. No carrier wiring is required for this internal bus. The board definition uses the standard Nordic `nordic,nrf7002-spi` driver binding and exposes the WLAN interface via `zephyr,wifi`.

The following internal MCU signals are documented **only to prevent application resource conflicts and explain Devicetree ownership**. They are not additional castellated pad connections.

| Signal | nRF54L15 GPIO | Zephyr role |
| --- | --- | --- |
| SCK | P2.01 | SPIM clock, `spi00` |
| MOSI | P2.02 | SPIM output |
| MISO | P2.04 | SPIM input |
| CS | P2.05 | Active-low chip select |
| IOVDD enable | P1.08 | Active-high nRF70 driver-owned control |
| BUCKEN | P1.06 | Active-high nRF70 driver-owned control |
| HOST_IRQ | P1.14 | Active-high nRF70 driver interrupt |
| COEX_REQ | P1.05 | Coexistence request |
| COEX_STATUS0 | P1.07 | Coexistence status |
| COEX_GRANT | P1.04 | Active-low grant; Devicetree declares pull-down |
| SW_CTRL1 / STATUS1 | P1.15 | Optional coexistence property |
| QSPI_DATA2 | P2.03 | Internal signal, reserved; not used in SPI mode |
| QSPI_DATA3 | P2.00 | Internal signal, reserved; not used in SPI mode |

The board uses an **8 MHz SPI** development configuration. The nRF70 driver owns the power-control and interrupt GPIOs; do not drive them independently from your application, duplicate them as GPIO aliases or reuse the bus pins for a carrier peripheral. The Devicetree pinctrl defines the default and sleep states of the bus. The reserved QSPI signals must not be interpreted as available carrier GPIOs or as a supported QSPI transport.

The BLE radio is integrated in the nRF54L15. The nRF7002 is a separate Wi-Fi companion, with its own driver and firmware. Glaz Compact includes no UWB transceiver.

### Bluetooth and Wi-Fi coexistence

The board exposes the hardware coexistence wiring via `nrf_radio_coex`, with compatible `nordic,nrf7002-coex`. In NCS 3.3.0 the three-wire MPSL implementation requires application opt-in (`CONFIG_MPSL_CX=y`, with the nRF700x coexistence implementation selected by the SDK/application as appropriate). The mere presence of this Devicetree node does not enable coexistence. The optional fourth-wire property is present, but not used by the NCS 3.3.0 three-wire driver. Validate concurrent radio use, scheduling and performance for the actual application.

### Regulatory configuration

The board declares nRF7002 transmit-power ceilings derived from Nordic's development reference configuration. They are binding-compliant development defaults, not module RF characterisation, certified EIRP limits or proof of product compliance. Keep country/regulatory configuration explicit for the deployment. Validate antenna integration, allowed channels and transmit-power ceilings with ABTC and the relevant test evidence before production. A firmware build does not itself qualify an end product.

## 3. Zephyr board-definition architecture

| File | Purpose |
| --- | --- |
| [board.yml](board.yml) | Board name, ABTC vendor, SoC, and supported revision D. |
| [Kconfig.glaz_compact](Kconfig.glaz_compact) | Selects the nRF54L15 application-core SoC for the board target. |
| [Kconfig.defconfig](Kconfig.defconfig) | Board-specific hardware stack protection default. |
| [glaz_compact_nrf54l15_cpuapp.dts](glaz_compact_nrf54l15_cpuapp.dts) | Main Devicetree: SoC resources, memory and flash, GPIO controllers, nRF7002 Wi-Fi and coexistence. |
| [glaz_compact_nrf54l15-pinctrl.dtsi](glaz_compact_nrf54l15-pinctrl.dtsi) | Nordic pinctrl groups for internal SPI, active and sleep states. |
| [glaz_compact_nrf54l15_cpuapp_defconfig](glaz_compact_nrf54l15_cpuapp_defconfig) | Baseline GPIO, SPI and MPU support. |
| [glaz_compact_nrf54l15_cpuapp.yaml](glaz_compact_nrf54l15_cpuapp.yaml) | Board test metadata and toolchain information. |
| [board.cmake](board.cmake) | Programming and debug runners. |

The board includes Nordic's nRF54L15 CPU application-core and partition descriptions. The chosen flash/RRAM, SRAM and code-partition nodes select the SoC's application resources. The board enables the necessary clock, GPIO, interrupt and regulator resources and the DC/DC regulator mode in the existing definition. It does not declare a carrier UART, a user LED, buttons, USB device or external storage. Bootloader, secure update, partition management, logging and optional peripherals are application decisions; inspect the resolved Devicetree and generated images before deployment.

## 4. Add carrier peripherals in your application's Devicetree overlay

A major advantage of Zephyr's board/application separation is that you do not need to modify Glaz Compact's board definition to describe your custom product. Keep your carrier peripherals in your own `app.overlay` (or an application board-specific overlay).

For example, the following demonstrates how to describe an **external** active-high LED connected to the exposed P0.03 pad L3. This is an example of a possible carrier circuit, not a component present on Glaz Compact. Only use this overlay if your carrier actually has that connection and is electrically suitable.

```dts
#include <zephyr/dt-bindings/gpio/gpio.h>

/ {
    leds {
        compatible = "gpio-leds";

        carrier_led: carrier_led {
            gpios = <&gpio0 3 GPIO_ACTIVE_HIGH>;
            label = "Carrier LED";
        };
    };

    aliases {
        led0 = &carrier_led;
    };
};
```

With a real carrier LED, the Zephyr Blinky sample can use the `led0` alias. For a carrier without an LED, use the RTT Hello World test instead.

Other applications can add I²C sensors, an external SPI device, UARTs, PWM or ADC inputs through compatible Devicetree nodes, pinctrl and application Kconfig. Select an actual available peripheral instance in the nRF54L15 SoC, check whether a serial peripheral shares hardware resources with another enabled instance, and verify pin assignment, external bus requirements and electrical levels. Do not simply copy pinctrl from an nRF54L15 DK: the DK has different external hardware.

For GPIO application code, prefer a Devicetree alias and Zephyr's GPIO helpers over hard-coded port and pin numbers. Example for the carrier LED above:

```c
#include <errno.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>

static const struct gpio_dt_spec led =
    GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);

int main(void)
{
    int ret;

    if (!gpio_is_ready_dt(&led)) {
        return -ENODEV;
    }

    ret = gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);
    if (ret < 0) {
        return ret;
    }

    return gpio_pin_set_dt(&led, 1);
}
```

In your application configuration enable `CONFIG_GPIO=y`. The board already enables baseline GPIO support. Use an application-specific return/error handling policy in a production application.

## 5. Build and verify

Follow the [complete VS Code guide](../README.md). Register the absolute `glaz-modules/fw` path in `nrf-connect.boardRoots` and use the same directory for `BOARD_ROOT` and `DTS_ROOT`. Select `glaz_compact/nrf54l15/cpuapp` from Custom boards. Start with a simple RTT console application and then move to BLE and Wi-Fi examples.

For Bluetooth, use the standard NCS/Zephyr Bluetooth host and controller configuration. For Wi-Fi, use an appropriate NCS nRF70 sysbuild application; for example, Nordic's `nrf/samples/wifi/scan` in NCS 3.3.0 selects scan-only firmware. For full networking, select the SDK's system-mode configuration. The module board support does not require ABTC's private application libraries. Network provisioning, credentials, TLS, updates and higher-level protocols are selected and implemented by the product application.

After building, verify the generated `zephyr.dts` and `.config` in the relevant application image directory:

- Board name and revision are correct.
- `zephyr,wifi` resolves to the nRF7002 WLAN interface when the Wi-Fi driver is configured.
- The nRF7002 remains on `spi00` and the driver owns its power and interrupt GPIOs.
- No carrier peripheral claims any internal radio pin or bus resource.
- Debug/console configuration matches the real carrier; RTT is useful when there is no UART.
- Application image composition, memory usage and regulatory settings are suitable for the intended product.

### Hardware bring-up checklist

1. Confirm module revision D and orientation before power is applied.
2. Connect all required supply and ground connections according to the kit/carrier documentation; verify the approved power arrangement and supply headroom.
3. Connect SWD and establish a debug session with the correct target.
4. Build and flash a minimal RTT application; confirm the target executes.
5. Test application GPIOs only with the intended carrier loads and voltage levels.
6. Evaluate BLE discovery and advertising, then Wi-Fi with the appropriate NCS sysbuild mode.
7. Validate low-power behavior, radio coexistence, antenna performance and the application's operating environment.

The public board package is derived from the NCS 3.3.0 Compact board source and its documented hardware mapping. This release's renamed target has undergone source-level review; fresh compilation and hardware runtime validation of this exact exported package must be performed before relying on it in production.

## 6. Technical documentation and support

- [Official Glaz Compact product page](https://abluethinginthecloud.com/modules/glaz-compact/)
- [Glaz module family](https://abluethinginthecloud.com/modules/)
- [Zephyr board support and VS Code setup](../README.md)
- [Nordic nRF54L15](https://www.nordicsemi.com/Products/nRF54L15)
- [Nordic nRF7002](https://www.nordicsemi.com/Products/nRF7002)
- [Nordic nRF Connect SDK v3.3.0](https://github.com/nrfconnect/sdk-nrf/tree/v3.3.0)
- [ABTC embedded firmware engineering](https://abluethinginthecloud.com/services/firmware-development/)
- [Request development kits or carrier integration support](https://abluethinginthecloud.com/contact-us/)

Contact ABTC for approved electrical specifications, mechanical footprint, antenna keep-out guidance and integration of your specific carrier. No component-level circuit values, internal design files, manufacturing data or proprietary application software are disclosed by this board package.

Copyright © 2026 A Blue Thing In The Cloud S.L.U. The board sources retain their [ABTC proprietary rights notice](../../LICENSES/LicenseRef-ABTC-Proprietary.txt). Contact ABTC for applicable use terms. Nordic and Zephyr dependencies retain their respective licences.

**A Blue Thing In The Cloud — When Technology Becomes Art**
