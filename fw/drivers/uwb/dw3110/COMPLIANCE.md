# Source review: Zephyr, MISRA-C, BARR-C and Doxygen

## Order of precedence

1. Zephyr API and build conventions, including Devicetree, device init and
   kernel concurrency contracts, take precedence.
2. MISRA-C-oriented safety and type/ownership practices for new ABTC code.
3. BARR-C-oriented readability and maintainability where compatible with Zephyr.

| Concern | Implementation / review |
| --- | --- |
| Device access | SPI and GPIO Devicetree specs; no SoC register access in the driver; Zephyr-native driver registration |
| ISR | No blocking calls, SPI or HAL; atomic count and binary semaphore only |
| Serialization | Device mutex; exactly one HAL instance checked at build time; whole-exchange ownership documented |
| Fixed-width fields | Explicit little-endian wire bytes, length checked before access, no packed application structures |
| Arithmetic | 40-bit mask; bounded modular intervals; binary64 before multiplication; reject invalid range before conversion |
| State and failures | Checked API returns, sticky HAL transport error, bounded wait/initialization attempts, no stale result on failed exchange |
| Documentation | File/function/parameter and structure documentation; example Doxyfiles include shared ABTC source |

## Known justified deviations and remaining work

- The Zephyr SPI ABI uses `void *` even for transmit buffers. The driver casts
  const qualification only at that boundary, where Zephyr does not modify TX
  data. The vendor `driver_list` also has a non-const pointer to an immutable
  descriptor; the isolated cast is required by that API. The TX frame is copied
  to a bounded mutable RAM buffer for the vendor transmit API.
- Zephyr `DEVICE_DT_INST_DEFINE`, GPIO/SPI DT macros, `BUILD_ASSERT`,
  `CONTAINER_OF` and logging macros are intentional framework usage. They are
  not replaced with bespoke low-level mechanisms to satisfy style rules.
- Unsigned wrap of exchange IDs and subtraction of 40-bit timestamps are
  deliberate modular arithmetic. Timing math converts to double to avoid
  overflow of the product of two valid intervals.
- Vendor API calls use legacy names and vendor types; the original vendor
  sources and licence notices are preserved separately. The vendor HAL is not
  asserted to conform to MISRA or BARR-C. The outer driver bounds its own waits
  and records transport failures; it cannot establish a formal bound for every
  internal third-party HAL operation. A validated vendor update and fault
  injection are required for production claims.
- Formal rule-by-rule MISRA-C analysis, approved deviation records, full Zephyr
  `checkpatch`, compiler diagnostics for the actual NCS toolchain, Doxygen
  generation and physical tests remain to be completed. This is a documented
  engineering review and source-level alignment, **not certified compliance**.
