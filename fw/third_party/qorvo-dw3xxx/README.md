# Pinned DW3xxx silicon HAL (third-party component)

The native [DW3110 device driver](../../drivers/uwb/dw3110/README.md) calls the
Qorvo silicon HAL to perform register access, PLL and RX PGF calibration,
PHY configuration, frame operations and timestamp readout. The HAL is a
separate build library, not the public Glaz device API.

## Exact provenance and licences

The selected files are unchanged, byte-for-byte copies from the public
[br101/zephyr-dw3000-decadriver](https://github.com/br101/zephyr-dw3000-decadriver)
repository at commit
[`d78557b56d1b34ca4b0025dc5af815b3c179d89a`](https://github.com/br101/zephyr-dw3000-decadriver/tree/d78557b56d1b34ca4b0025dc5af815b3c179d89a)
(DW3xxx HAL version 08.02.02). The exact imported subset is the DW3000 silicon
implementation, common interface/API/types/version/private/range-signal-level
files, qmath, and the compatibility wrapper and its header. Both original
licence texts are retained:

- [Qorvo HAL licence](dwt_uwb_driver/LICENSES/LicenseRef-QORVO-2.txt), including
  source/binary redistribution conditions and use with Qorvo ICs only.
- [ISC licence and Bruno Randolf attribution](LICENSE.txt), applicable to
  original upstream integration material where specified; the Qorvo files
  retain their own copyright and SPDX identifiers.

The original upstream host SPI/GPIO port, DW3720 silicon implementation,
examples and unrelated files are not included. The ABTC CMake integration is
new; it selects `CONFIG_DW3000_CHIP_DW3000` only for this library. This is a
public source dependency, not a copy of private Trolley firmware. No change to
Qorvo calibration algorithms or to vendor file licensing is implied.

ABTC's repository-level proprietary notice does not override third-party
licences. Do not relicense vendor code as ABTC or Apache-2.0. Any future
Zephyr upstream proposal must agree a suitable driver API and a permitted
separate HAL dependency with maintainers; this vendor snapshot is not proposed
as Apache-licensed Zephyr core source.

The HAL legacy API uses a single global context and may ignore SPI callback
return values. The native driver serializes access, retains the first transport
error, checks calibration and identity, and fails closed on communication
faults. The upstream HAL remains outside the scope of ABTC coding-rule and
Doxygen coverage; inspect its original documentation and licence for details.
