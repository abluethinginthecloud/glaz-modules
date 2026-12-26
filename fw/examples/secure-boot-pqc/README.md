# Post-quantum secure boot on the nRF54L15 — MCUboot, ML-DSA-65 and Zephyr RTOS

<p align="center"><a href="https://abluethinginthecloud.com/modules/glaz-big/"><img src="../../../assets/glaz-big.webp" width="340" alt="Glaz BIG wireless module with the Nordic nRF54L15 used for the post-quantum secure boot example"></a></p>

<p align="center"><strong>How much flash, RAM and boot time does a second firmware signature take?</strong><br>A hands-on embedded security example by A Blue Thing In The Cloud (ABTC), Valencia, Spain.</p>

[Glaz BIG product and datasheet](https://abluethinginthecloud.com/modules/glaz-big/) · [Board setup](../../boards/README.md) · [Hardware and pinout](../../boards/Glaz-Big/README.md) · [All firmware examples](../README.md)

**Author:** [Javier Longares Abaiz](mailto:j.longares@abluethinginthecloud.com) · **Company:** [A Blue Thing In The Cloud (ABTC)](https://abluethinginthecloud.com/)

## Overview

Can a Nordic nRF54L15 verify a post-quantum firmware signature inside a write-protected MCUboot partition? On **Glaz BIG**, the complete bootloader linked at **55,124 bytes** within a **62 KiB** partition. In one successful hardware boot, the ML-DSA-65 step took **69.158 ms** over a 39,200-byte signed image. MCUboot then started the Zephyr application.

This example implements **hybrid firmware signing** with Ed25519 and ML-DSA-65. Both signatures must pass on every boot. You can build the firmware in nRF Connect for VS Code, capture timing and stack usage over SEGGER RTT, and test how the device responds to a single changed signature bit.

> **Tested on Glaz BIG** — MCUboot started the application with both signatures valid. With one bit changed in the ML-DSA-65 signature, the Ed25519 check still passed and MCUboot blocked execution. [Compare the two RTT captures](#boot-time-and-memory-measurements).

## Contents

- [Glaz module compatibility](#glaz-module-compatibility)
- [How hybrid secure boot works](#how-hybrid-secure-boot-works)
- [Firmware image and RRAM layout](#firmware-image-and-rram-layout)
- [1. Prepare the signing keys](#1-prepare-the-signing-keys)
- [2. Build and flash in VS Code](#2-build-and-flash-in-vs-code)
- [3. Capture the boot trace](#3-capture-the-boot-trace)
- [4. Test signature rejection and recovery](#4-test-signature-rejection-and-recovery)
- [Boot time and memory measurements](#boot-time-and-memory-measurements)
- [Troubleshooting](#troubleshooting)
- [Source code and host tests](#source-code-and-host-tests)

## Glaz module compatibility

| Example | Glaz UltraCompact | Glaz Compact | Glaz BIG |
| --- | :---: | :---: | :---: |
| Post-quantum secure boot on nRF54L15 | Yes | Yes | Yes |

All three Glaz modules share the Nordic nRF54L15 application core and internal RRAM used by this example. Signature verification runs entirely on the microcontroller, independently of Wi-Fi, UWB and Bluetooth. A J-Link SWD connection provides programming and RTT output. The application prints a heartbeat every two seconds.

Select the CPUAPP target for your hardware in the [Glaz board guide](../../boards/README.md). The repository provides `glaz_big/nrf54l15/cpuapp` and `glaz_compact/nrf54l15/cpuapp`. For UltraCompact, use a matching nRF54L15 board definition for your carrier.

## How hybrid secure boot works

The engineering question is simple. If the classical signature still passes, can the bootloader enforce a second, post-quantum signature before handing control to the application?

1. **Sign the Zephyr firmware.** The standard MCUboot tooling authenticates the firmware with Ed25519 over a SHA-256 digest. The image includes the header, payload and MCUboot metadata.
2. **Sign the complete result.** [The packaging tool](lab.py) verifies the first signature and signs the entire MCUboot prefix through the last regular TLV, including the Ed25519 signature. It uses ML-DSA-65 with the fixed context `ABTC-GLAZ-NRF54L15-MCUBOOT-V1`.
3. **Run the standard MCUboot checks.** The [boot hook](gate/hook.c) calls `boot_go` once. It checks the selected image address before reading the second signature.
4. **Verify the post-quantum signature.** [The C verifier](gate/verify.c) checks the image boundaries and calls the portable [mldsa-native implementation](https://github.com/pq-code-package/mldsa-native/tree/fa0b153bbb8a7adfec9ffa8164ed019f9e8a5d70). Both checks must succeed for the hook to authorize handoff.

ML-DSA is the digital signature scheme standardized in [NIST FIPS 204](https://csrc.nist.gov/pubs/fips/204/final). This example applies post-quantum cryptography to **firmware authenticity and integrity**. Firmware confidentiality and key establishment are separate design decisions.

### Which secure boot example should I use?

| Your engineering task | Example |
| --- | --- |
| Measure ML-DSA-65 verification and require both signatures on a single application image | This Glaz BIG example |
| Provision Ed25519 keys in the Nordic KMU and build a two-stage chain with NSIB and MCUboot | [Secure Boot with NSIB and MCUboot](../secure-boot/README.md) |
| Exercise firmware delivery and image swaps over Bluetooth LE | [BLE FOTA with internal RRAM](../fota-ble/README.md) or [external SPI NOR](../fota-ble-external-flash/README.md) |

> **Development profile** — Use a spare, unprovisioned module. Programming replaces the first-stage firmware. This single-slot experiment assumes a trusted bootloader, trusted public keys and stable image contents during verification. Production designs also need a protected root of trust, key lifecycle management, rollback policy, debug access controls and an update and recovery strategy. The example uses development keys and omits NSIB, KMU provisioning and OTA recovery.

## Firmware image and RRAM layout

| Region | Start | Capacity | Purpose |
| --- | --- | ---: | --- |
| MCUboot | `0x00000` | 62 KiB | Bootloader, both verification paths and public keys |
| Reserved gap | `0x0F800` | 194 KiB | Keeps the application start address fixed |
| Primary slot | `0x40000` | 1 MiB | MCUboot image followed by the ML-DSA-65 signature |

On this nRF54L configuration, FPROTECT uses two 31 KiB RRAMC regions. The [partition layout](layout.dtsi) applies the resulting 62 KiB limit to MCUboot. The linker and packaging tool both enforce it. The application and bootloader use RAM at different times.

### What changes in the signed firmware?

| Part of the measured image | Size | Location |
| --- | ---: | --- |
| Application payload | 37,008 B | Inside the MCUboot prefix |
| Complete Ed25519-signed prefix | 39,200 B | Start of the application slot |
| ML-DSA-65 signature | 3,309 B | Immediately after the regular TLVs |
| Combined application image | 42,509 B | Before HEX alignment padding |
| ML-DSA-65 public key | 1,952 B | Inside MCUboot |

The appended signature is specific to this Glaz example. Standard MCUboot image tools validate the classical layer. The Glaz hook enforces the additional signature. This distinction matters when selecting the file to program.

## 1. Prepare the signing keys

Install **nRF Connect SDK 3.3.0**, its matching toolchain, the nRF Connect extension for VS Code, SEGGER J-Link software, Git and Python 3.10 or 3.12. Follow the [Glaz board setup guide](../../boards/README.md) for SDK installation and board discovery.

Use a separate Python environment for signing. The disposable private keys are unencrypted. Keep the lab directory outside Git and restrict access to it.

Open PowerShell at the repository root. Run the following once. For Python 3.12, substitute `py -3.12` for `py -3.10`.

```powershell
$env:GLAZ_PQC_HOME = "$HOME\.glaz-pqc"
$Lab = $env:GLAZ_PQC_HOME
py -3.10 -m venv "$Lab\venv"
$Python = "$Lab\venv\Scripts\python.exe"
& $Python -m pip install cryptography==50.0.0 intelhex==2.3.0
git clone https://github.com/pq-code-package/mldsa-native.git "$Lab\mldsa-native"
git -C "$Lab\mldsa-native" checkout --detach fa0b153bbb8a7adfec9ffa8164ed019f9e8a5d70
& $Python .\fw\examples\secure-boot-pqc\lab.py init
```

Check that the lab directory contains `ed25519.pem`, `ml65.seed`, `glaz_pub.h`, `venv` and `mldsa-native`. Reuse this key pair for all three tests.

In Windows, open **System → Advanced system settings → Environment Variables**. Under user variables, create `GLAZ_PQC_HOME` with the absolute path printed by `$Lab` in PowerShell, for example `C:\Users\Example\.glaz-pqc`. Restart VS Code so the extension inherits it.

## 2. Build and flash in VS Code

Open `fw/examples/secure-boot-pqc` with **File → Open Folder**. Under **Settings → nRF Connect → Board Roots**, add the absolute path to the checkout's `fw` directory. Keep a single Glaz board root active.

In **nRF Connect → Applications → Add Build Configuration**, use these settings.

| Setting | Value |
| --- | --- |
| SDK and toolchain | 3.3.0 |
| Board target | CPUAPP target for your module, e.g. `glaz_big/nrf54l15/cpuapp` for Glaz BIG |
| Sysbuild | Enabled |
| Build directory | `build` |
| Kconfig files and Devicetree overlays | Automatic |
| Optimization | Project default |
| Extra CMake arguments | Empty for a new configuration |
| Generate only | Unchecked |

1. Click **Generate and Build**. For an older configuration, remove the previous path arguments and run **Pristine Build** once.
2. Select the **top-level Sysbuild configuration** in Actions. Use **Build** for subsequent builds. The [Sysbuild entry point](sysbuild/CMakeLists.txt) sets the board and DTS roots, registers the gate module and passes the signing key to Kconfig.
3. Save the two linker memory reports, `GLAZ_PACKAGE` and the SHA-256 checksum. Confirm `GLAZ_FLASH mode=VALID` before programming.
4. Connect the powered Glaz module over SWD. Close any active J-Link session. Click **Actions → Flash** and check the programming log for `glaz-flash.hex`.

### Which HEX file should I program?

| Path relative to the build directory | Purpose |
| --- | --- |
| `glaz-hybrid.hex` | Valid combined bootloader and application for manual programming |
| `negative-invalid-pq.hex` | Deliberately altered combined image for rejection testing |
| `secure-boot-pqc/zephyr/glaz-flash.hex` | Copy of the selected combined image used by the application runner |

Sysbuild builds both domains. The application runner programs both regions in one operation. MCUboot remains a build dependency and is marked build-only for the flash sequence. The stock merged HEX and ordinary application HEX lack the appended signature.

**Manual programming with J-Link** — In nRF Connect for Desktop, open Programmer, select your probe and load only `glaz-hybrid.hex`. Use **Erase & write** on the spare test unit. This operation erases existing firmware. Close Programmer before opening RTT.

### Alternative build from the SDK terminal

Open an **NCS 3.3.0** PowerShell terminal at the Glaz checkout root:

```powershell
.\fw\examples\secure-boot-pqc\build.ps1
```

The wrapper writes to `$HOME\.glaz-pqc\build` and leaves programming to the operator. Move the previous build directory aside before running the wrapper again. Keep the keys in the parent directory.

## 3. Capture the boot trace

Open **Connected Devices → J-Link → RTT → Connect to RTT**. Select the application core, channel 0 and automatic address discovery. Keep RTT attached and reset the module.

### Positive test — both signatures valid

The following Glaz BIG capture shows the transition from MCUboot to the application.

```text
I: Starting bootloader
GLAZ_BOOT v=1 ed_ok=1 selected=1 pq_rc=0 decision=ACCEPT
GLAZ_SIZE prefix_B=39200 payload_B=37008 pk_B=1952 sig_B=3309 slot_B=1048576
GLAZ_TIME timer_Hz=1000000 boot_go_ticks=7111 pq_ticks=69158 boot_go_us=7111 pq_us=69158 decision_ms=98
GLAZ_STACK configured_B=81920 free_after_boot_go_B=80440 free_after_pq_B=38376
I: Bootloader chainload address offset: 0x40000
I: Image version: v0.0.0
I: Jumping to the first image slot
GLAZ_APP alive uptime_ms=1
GLAZ_APP alive uptime_ms=2001
GLAZ_APP alive uptime_ms=4001
GLAZ_APP alive uptime_ms=6001
GLAZ_APP alive uptime_ms=8001
GLAZ_APP alive uptime_ms=10001
```

`ACCEPT` records the hook's decision. The jump and repeating `GLAZ_APP` lines confirm that the application actually ran. Application uptime starts with its own Zephyr kernel.

## 4. Test signature rejection and recovery

Keep the valid build. Create a second build configuration using the same board, toolchain and Sysbuild settings. Name the directory `build-negative` and enter this single **Extra CMake argument**.

```text
-DGLAZ_TEST_INVALID_PQ=ON
```

Use **Generate and Build**, check the mode, then **Actions → Flash** for the selected top-level configuration. Clear the RTT terminal and reset between tests.

| Step | Build log | Expected RTT result |
| --- | --- | --- |
| 1. Valid image | `GLAZ_FLASH mode=VALID` | `ed_ok=1`, `pq_rc=0`, `ACCEPT` and repeating heartbeat |
| 2. Altered signature | `GLAZ_FLASH mode=INVALID_PQ` | `ed_ok=1`, `selected=1`, `pq_rc=-6`, `REJECT` and no new heartbeat |
| 3. Restore the original build | `GLAZ_FLASH mode=VALID` | `ACCEPT` and heartbeat return |

The packager flips one bit in the last byte of the ML-DSA-65 signature. The Ed25519-signed prefix remains intact. Compare the two files **from the same build** to isolate this single change. Separate builds can generate different signatures.

### Negative test — valid Ed25519, invalid ML-DSA-65

This is the RTT output captured on Glaz BIG with the negative test enabled.

```text
I: Starting bootloader
GLAZ_BOOT v=1 ed_ok=1 selected=1 pq_rc=-6 decision=REJECT
GLAZ_SIZE prefix_B=39200 payload_B=37008 pk_B=1952 sig_B=3309 slot_B=1048576
GLAZ_TIME timer_Hz=1000000 boot_go_ticks=7144 pq_ticks=68223 boot_go_us=7144 pq_us=68223 decision_ms=98
GLAZ_STACK configured_B=81920 free_after_boot_go_B=80440 free_after_pq_B=38344
E: Unable to find bootable image
```

**Why does MCUboot report “Unable to find bootable image” when the application is present?** The first two flags explain the sequence. `ed_ok=1` means the standard MCUboot path, including the Ed25519 check, succeeded. `selected=1` confirms that the image header was present at the expected slot offset. The hook then ran ML-DSA-65 verification.

The [pinned verifier](https://github.com/pq-code-package/mldsa-native/blob/fa0b153bbb8a7adfec9ffa8164ed019f9e8a5d70/mldsa/mldsa_native.h) returns `-6` (`MLD_ERR_INVALID_SIGNATURE`). The [hook](gate/hook.c) records `REJECT` and returns failure. With a single application slot, MCUboot has no other candidate. The trace ends before the jump, and the application produces no heartbeat. **This is the expected result of the negative test.** It demonstrates that a valid classical signature alone cannot authorize execution.

### Recovery check

For recovery, select the original `build` configuration and flash again. If reusing a test directory, set `-DGLAZ_TEST_INVALID_PQ=OFF` explicitly and run **Pristine Build**. CMake caches the option. Clear the RTT terminal and confirm a fresh `ACCEPT`, the jump to `0x40000` and a new sequence of `GLAZ_APP` messages. Recovery is a follow-up check, separate from the two captures above.

## Boot time and memory measurements

Each column represents **one hardware run** on Glaz BIG. The two traces show the same image sizes and the same successful classical check. The decisive difference is the ML-DSA-65 return code.

| RTT measurement | Valid signature | Altered signature |
| --- | ---: | ---: |
| `ed_ok` / `selected` | 1 / 1 | 1 / 1 |
| `pq_rc` | 0 | -6 |
| `decision` | ACCEPT | REJECT |
| MCUboot `boot_go_us` | 7.111 ms | 7.144 ms |
| ML-DSA-65 step `pq_us` | 69.158 ms | 68.223 ms |
| Sum of timed sections | 76.269 ms | 75.367 ms |
| MCUboot uptime `decision_ms` | 98 ms | 98 ms |
| Main stack remaining after `boot_go` | 80,440 B | 80,440 B |
| Main stack remaining after ML-DSA-65 | 38,376 B | 38,344 B |
| Estimated peak main stack used | 43,544 B | 43,576 B |
| Application heartbeat | Every 2 s | None |

### How to read the RTT fields

- **`GLAZ_BOOT`** — `v=1` identifies the trace format. The firmware version appears separately as `Image version`. A zero `pq_rc` indicates successful verification when `selected=1`. With `selected=0`, the hook skips the second check.
- **`GLAZ_SIZE`** — `payload_B` counts the 37,008 application bytes. `prefix_B` includes the header and MCUboot metadata, bringing the message verified by ML-DSA-65 to 39,200 bytes. `pk_B` and `sig_B` give the public key and signature sizes. `slot_B` is the full slot capacity. Equal sizes are consistent with a bit flip. The [host test](test_host.py) checks the exact byte and bit changed within a build.
- **`GLAZ_TIME`** — At `timer_Hz=1000000`, one timer tick equals one microsecond. `boot_go_ticks` covers image selection, hashing and Ed25519 verification. `pq_ticks` covers parsing and ML-DSA-65 verification. The `_us` fields convert these intervals to microseconds. `decision_ms` includes kernel startup and other work outside both intervals, with millisecond resolution. Both runs reached 98 ms on that clock. A single pair of runs provides no estimate of typical timing variation.
- **`GLAZ_STACK`** — Subtract `free_after_pq_B` from `configured_B` (81,920 B) to estimate the main stack high-water mark. The increase between checkpoints was 42,064 B for acceptance and 42,096 B for rejection. These estimates reflect the deepest observed stack use up to each checkpoint. Keep headroom for other images, compiler settings and execution paths.
- **`GLAZ_APP`** — Only the application emits this line. Its own uptime and repeating heartbeat distinguish successful execution from the earlier authorization decision.

### Linker memory reports

| Measurement | Linked size | Interpretation |
| --- | ---: | --- |
| MCUboot flash | 55,124 B | 8,364 B free within the protected partition |
| MCUboot RAM | 91,648 B | Includes the 81,920 B main stack allocation |
| Application flash / RAM | 39,056 B / 10,624 B | Separate Zephyr application linker report |

**Why does the first heartbeat arrive later?** The hook deliberately waits one second before printing and three seconds afterward so RTT can capture the boot lines. Both waits occur after the measured decision. Measuring reset-to-application latency requires a separate end-to-end measurement.

**How should I repeat the benchmark?** Save the module name, SDK, toolchain, build settings, image checksum and size. Record at least ten resets of the same image, then the negative and recovery runs. Report median and range separately for each path. The timer here runs at 1 MHz. Use `timer_Hz` to interpret ticks, and use an external current monitor for energy. A matched Ed25519-only build is needed to isolate the extra flash and RAM cost.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| Glaz board missing or listed twice | Select the public checkout's `fw` directory in Board Roots and remove duplicate board definitions. |
| `malformed string literal` for the signing key | Clear old path arguments, verify `GLAZ_PQC_HOME` and run a pristine build. |
| Python fails to import `_rust` | Check that the isolated lab interpreter has the pinned packages. The packaging target isolates Python from Nordic SDK paths. |
| `Can not FPROTECT region that big` | Check the MCUboot overlay and the 62 KiB partition. Keep both protection regions enabled. |
| `ed_ok=1` and `pq_rc=-6` in the valid configuration | Check the flash mode, programmed file and key pair. A missing signature and a deliberately corrupted signature can both produce rejection. |
| `selected=0` | The hook skipped the post-quantum step. Inspect the classical check and selected slot first. |
| Only `GLAZ_APP` appears | Select **Specify RTT memory address** and use `_SEGGER_RTT` from `build/mcuboot/zephyr/zephyr.map`. The application may use a different buffer. |
| A stack reading is `4294967295` | The high-water query was unavailable. Exclude that sample. |

## Source code and host tests

| File | Responsibility |
| --- | --- |
| [sysbuild.conf](sysbuild.conf) and [MCUboot configuration](sysbuild/mcuboot.conf) | Single-slot boot, Ed25519, write protection and RTT |
| [layout.dtsi](layout.dtsi) | Shared memory map |
| [gate/CMakeLists.txt](gate/CMakeLists.txt) | Library revision checks and verification-only build |
| [gate/hook.c](gate/hook.c) and [gate/verify.c](gate/verify.c) | Boot selection, validation, timing and handoff decision |
| [lab.py](lab.py) | Key generation, signing, packaging and negative image |
| [src/main.c](src/main.c) | Application heartbeat |
| [test_host.py](test_host.py) | Image parsing, signature verification and HEX regression checks |

### Linux host regression tests

Use an isolated Python 3.12 environment, GCC or Clang, Git and the same pinned
library. Run from this example directory:

```sh
export GLAZ_PQC_HOME="$(mktemp -d)"
python3 -m venv "$GLAZ_PQC_HOME/venv"
. "$GLAZ_PQC_HOME/venv/bin/activate"
python -m pip install cryptography==50.0.0 intelhex==2.3.0 imgtool==2.5.2
git clone https://github.com/pq-code-package/mldsa-native.git "$GLAZ_PQC_HOME/mldsa-native"
git -C "$GLAZ_PQC_HOME/mldsa-native" checkout --detach fa0b153bbb8a7adfec9ffa8164ed019f9e8a5d70
python test_host.py -v
```

The tests use disposable keys, real imgtool signatures with and without
protected TLVs, and the portable target C verifier. They check wrong keys,
missing or altered signatures, malformed lengths, modified data and HEX
round trips. The mock boot binary in the packaging test is only a fixture.
Host results do not cover the Zephyr hook or the physical reset sequence.

## References and support

- [NIST FIPS 204 — Module-Lattice-Based Digital Signature Standard](https://csrc.nist.gov/pubs/fips/204/final)
- [MCUboot hook interface](https://github.com/nrfconnect/sdk-mcuboot/blob/ncs-v3.3.0/boot/bootutil/include/bootutil/boot_hooks.h) · [Single-slot loader](https://github.com/nrfconnect/sdk-mcuboot/blob/ncs-v3.3.0/boot/zephyr/single_loader.c)
- [Implementing secure boot on the nRF54L15 with Ed25519 and MCUboot](https://abluethinginthecloud.com/nrf54l15-secure-boot-ed25519-mcuboot/)
- [Post-quantum cryptography on Glaz modules](https://abluethinginthecloud.com/glaz-nrf54l15-post-quantum-cryptography/)
- [Discuss firmware signing, secure boot integration or a Glaz BIG development kit with ABTC](https://abluethinginthecloud.com/contact-us/)

Copyright © 2026 A Blue Thing In The Cloud S.L.U. Source files retain their applicable [ABTC rights notice](../../LICENSES/LicenseRef-ABTC-Proprietary.txt). Nordic, Zephyr, MCUboot and mldsa-native dependencies retain their respective licences.

**When Technology Becomes Art**
