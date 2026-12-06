# DW3110 raw UWB device driver for Zephyr RTOS

Native out-of-tree support for the Qorvo DW3110 on Glaz BIG, maintained by
A Blue Thing In The Cloud. It is not the DW1000 driver and is not yet a driver
accepted into the upstream Zephyr project.

## Design and device API

`CONFIG_DW3110=y` builds the device registered using `DEVICE_DT_INST_DEFINE`
for the `qorvo,dw3110` SPI binding. The module at `fw/zephyr/module.yml`
exposes the board, bindings, Kconfig and build integration to Zephyr. The
[public header](../../../include/glaz/drivers/dw3110.h) has a small, blocking,
thread-context API:

| Method | Contract |
| --- | --- |
| `dw3110_configure` | Reset, identify C0 silicon, initialize/calibrate PLL and RX PGF, program PHY, RF and antenna delays |
| `dw3110_tx` | Immediate raw frame transmission, hardware FCS, actual adjusted 40-bit TX timestamp |
| `dw3110_rx` | Bounded receive, CRC and CIA completion checks, frame length validation, actual Ipatov RX timestamp |
| `dw3110_get_info` | Cached device ID, last status, cumulative IRQ edges, configured state |

Frame buffers contain 1–125 MAC bytes without the hardware FCS (standard PHR).
The driver owns the SPI, CS, reset, IRQ and vendor context. Callers must
serialize whole multi-frame exchanges; individual calls are protected by a
mutex. The ISR only increments a counter and releases a semaphore; all SPI and
HAL calls occur in thread context. Waits have software deadlines and a 2 ms
status fallback for missed edges. Each operation clears documented W1C event
bits before starting and after stopping; no stale timestamps are reported on
failure. Receiver timeout and invalid-frame errors leave the driver ready to
retry; SPI failures, radio faults and failed initialization hold reset asserted
and require reconfiguration. Vendor callback errors remain sticky across HAL
functions that return void. No allocation of application frame buffers from the
heap is needed.

Supported profiles: standard PHR, code 9, Decawave 8-symbol SFD, STS off,
PDoA off, channel 5 or 9, 128 symbols / 6.8 Mbit/s or 1024 symbols /
850 kbit/s. The samples use the second profile on channel 5. Only that sample
configuration is intended for the initial board validation; other profiles
are implemented but not measured. The antenna delays and TX RF register values
are supplied by the caller, not claimed as Glaz production calibration.

## Hardware and HAL

Glaz BIG Rev B has DW3110 C0 ID `0xDECA0302`, already observed in the separate
read-only bring-up on development hardware. It uses hardware SPIM30 with GPIO
CS, active-high IRQ and active-low bidirectional RSTn. RSTn is asserted open
drain and released to input. Startup SPI is bounded to 2 MHz; a separate
Devicetree-derived operational descriptor permits up to 8 MHz after PLL lock
and ID re-verification. The driver requires one enabled instance because the
pinned HAL uses global context. CS wake-up pulses occur only before probe and
assume the dedicated UWB bus. The base board definition remains unchanged.

The [third-party HAL](../../../third_party/qorvo-dw3xxx/README.md) performs
silicon-specific initialization and calibration. This implementation uses the
DW3110 standard five-byte TX timestamp and adjusted Ipatov RX timestamp, not
an alternate DW3300Q timestamp layout. It does not import any private
application source, custom register-map patches, or board-specific RF
calibration from other products. No PLL-lock bypass is applied. The driver
explicitly verifies PLL lock as well as the vendor configure return value.

## Standards and scope

ABTC-authored source follows Zephyr conventions first: Device model,
Devicetree resource descriptors, Kconfig, SPI and GPIO APIs, kernel primitives,
logging and negative errno returns. Then the source applies MISRA-C and BARR-C
oriented practices: fixed-width wire data, explicit bounds and conversions,
no structure overlays on received bytes, no unchecked caller frame lengths,
serialized driver state, local ownership, deliberate error handling and
Doxygen contracts. See [coding review and limitations](COMPLIANCE.md).

The device API deliberately does not pretend to implement Zephyr's full
IEEE 802.15.4 network interface: there is no MAC association, CCA/ACK service,
FiRa interoperability, security/STS, continuous RX callback or multi-instance
support. A future upstream submission must agree the subsystem interface and
HAL licensing/integration with Zephyr maintainers; board and application tests
must precede submission. The ABTC code retains the repository licence until
an authorized upstream licence decision is made.

## Examples and verification

- [UWB initiator](../../../examples/uwb-initiator/README.md) — computes range and prints it via RTT.
- [UWB responder](../../../examples/uwb-responder/README.md) — reports actual hardware timestamps.
- [Common protocol and equation](../../../examples/uwb-common/README.md).
- [Host unit tests](../../../tests/uwb/twr/README.md).

The portable protocol and calculation have been compiled and exercised on a
host. The NCS 3.3.0 source interfaces were reviewed; an actual NCS cross-build,
radio exchange, IRQ measurement, calibration, spectrum validation and final
Rev B hardware testing remain to be completed. Build both samples and test
with two modules before treating this as working ranging hardware. Generate
Doxygen from either example directory with `doxygen Doxyfile`.
