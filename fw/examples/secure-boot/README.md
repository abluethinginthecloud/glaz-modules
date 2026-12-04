# Secure Boot on Glaz Modules — nRF54L15, Zephyr, Ed25519 and MCUboot

<p align="center"><a href="https://abluethinginthecloud.com/modules/"><img src="../../../assets/glaz-module-family.jpg" width="850" alt="Glaz Modules by A Blue Thing In The Cloud: Glaz UltraCompact, Glaz Compact and Glaz BIG, based on Nordic nRF54L15"></a></p>

<p align="center"><strong>Trust your firmware before executing it.</strong><br> A practical embedded security example by A Blue Thing In The Cloud (ABTC), Valencia, Spain.</p>

[Glaz Modules product information](https://abluethinginthecloud.com/modules/) · [Configure VS Code and select a Glaz board](../../boards/README.md) · [Request engineering support](https://abluethinginthecloud.com/contact-us/)

**Author:** [Javier Longares Abaiz](mailto:j.longares@abluethinginthecloud.com) · **Company:** [A Blue Thing In The Cloud (ABTC)](https://abluethinginthecloud.com/)

## Overview

Secure Boot is a foundational security control for connected embedded products. It provides a chain of authenticated execution: each boot stage verifies the next stage before transferring control to it. A correctly provisioned and protected device can reject firmware that is not authorised by its trusted signing identity or whose authenticated contents have been altered.

This example demonstrates a two-stage secure boot architecture for the Glaz wireless module family, using the Nordic nRF54L15, nRF Connect SDK 3.3.0, Nordic Secure Immutable Bootloader (NSIB, also called B0), MCUboot, Ed25519 signatures and the nRF54L15 Key Management Unit (KMU).

The demonstration application deliberately does very little: after starting it prints a periodic message over SEGGER RTT. It needs no Wi-Fi connection, external flash, display or carrier LED. This isolates the boot chain from unrelated application functionality, makes it easier to understand, and provides a useful basis for developing a secure OEM product.

> **Development profile, not a production security configuration.** This example intentionally keeps debug and recovery access available and does not permanently lock BOOTCONF. It demonstrates authenticated boot using a provisioned trust chain, but does not establish resistance to an adversary who can replace the root bootloader or access unrestricted SWD. Use only a dedicated clean development module. Do not install on a production device or one containing data you need to preserve.

| Item | Implementation |
| --- | --- |
| Hardware | Glaz Modules (Nordic nRF54L15) |
| SDK | nRF Connect SDK v3.3.0 |
| Build system | Zephyr sysbuild |
| First boot stage | NSIB / B0 |
| Second boot stage | MCUboot, signed S0/S1 banks |
| Signing algorithm | Ed25519, two independent development identities |
| Verification key storage | nRF54L15 KMU, public keys only |
| Application storage | Internal CPUAPP RRAM, two application slots |
| Debug output | SEGGER RTT |
| Programming | One local J-Link via Nordic nRF Util |

## Glaz module compatibility

**Compatible modules: Glaz UltraCompact, Glaz Compact and Glaz BIG.** All three modules share the Nordic nRF54L15 host MCU, including CPUAPP RRAM, Ed25519 verification support and the Key Management Unit (KMU) required by this example. No nRF7002 Wi-Fi radio or Qorvo UWB transceiver is required.

| Glaz wireless module | Compatibility |
| --- | :---: |
| [Glaz UltraCompact](https://abluethinginthecloud.com/modules/glaz-ultracompact/) | Yes |
| [Glaz Compact](https://abluethinginthecloud.com/modules/glaz-compact/) | Yes |
| [Glaz BIG](https://abluethinginthecloud.com/modules/glaz-big/) | Yes |

Compatibility refers to the module's hardware capabilities, independently of whether a dedicated board definition is supplied in this repository.

## Why Secure Boot matters

A microcontroller executes the instructions stored in its program memory. Without a trusted verification step, the fact that a firmware image has the expected file name, version, checksum or update origin does not establish that the image was authorised by its manufacturer.

Firmware is particularly important because it controls a product's network interfaces, sensors, actuators, secrets and persistent configuration. Authenticating executable firmware can prevent a corrupted or unauthorised image from becoming the software that controls the product, provided the root of trust and its verification policy are protected.

| Threat or failure | What a protected authenticated boot chain helps achieve |
| --- | --- |
| Unauthorised firmware replacement | Reject images that lack a valid signature from an accepted signing identity. |
| Modification of a signed image after release | Detect changes to authenticated contents before execution. |
| Installation of a counterfeit firmware image | Distinguish an authorised signed image from one produced by an unrelated party. |
| Unauthorised replacement of an updateable bootloader | Authenticate the second-stage bootloader before giving it control. |
| Accidental corruption of signed code | Refuse execution when verification fails; a validated recovery design is still needed. |
| Use of an old but correctly signed image | Requires a separately designed anti-rollback policy. Application anti-rollback is **not enabled** in this example. |

Secure Boot is not the same as encryption. It establishes authenticity and integrity of the authenticated image, not confidentiality of the firmware. It does not patch vulnerable application code, replace TLS, protect every runtime memory region, prevent all physical attacks, or establish that a device is safe to operate. For products exposed to physical access, protection of the boot root, debug policy and fault-resistant verification are essential parts of the product security architecture.

## How the chain works

```mermaid
flowchart TD
    R["Reset: NSIB / B0"] --> V{"Authenticate MCUboot"}
    K1["KMU: bootloader verification public key"] --> V
    V -->|Accepted| M["MCUboot S0 or S1"]
    V -->|Rejected| E["Refuse unauthenticated execution"]
    M --> A{"Authenticate primary application"}
    K2["KMU: application verification public key"] --> A
    A -->|Accepted| P["Zephyr application"]
    A -->|Rejected| E
    P --> L["RTT: application running"]
```

The boot process is deliberately separated into two verification relationships:

1. **NSIB/B0** is the first-stage root in this architecture. At reset it validates an eligible signed MCUboot image before handing over execution. Its normal production role depends on protecting B0 and the boot configuration against unauthorised modification.
2. **MCUboot** is the authenticated, updateable second stage. The S0/S1 banks permit the architecture to accommodate a signed replacement of that stage. MCUboot checks the application in the primary slot on every boot.
3. **Application** is the final executable. Its signing key is independent from the key that authorises the second-stage bootloader. The application cannot be treated as trusted merely because programming the device succeeded.

The key used to sign MCUboot is separate from the key used to sign the application. This separation is useful in production because it permits different approval processes, access controls and key lifecycles for the bootloader and the frequently updated application.

### Digital signatures and the Key Management Unit

Ed25519 is a public-key digital signature algorithm. The signing environment holds a private key, and the device receives corresponding public verification material. The private key is not needed to verify the signature and must not be stored on the target or in a Git repository.

In this example NSIB uses the Nordic hardware-backed verification configuration. MCUboot uses Ed25519 with the NCS 3.3.0 supported hashed-image configuration and KMU verification keys. The SDK's signing tools generate the compatible image metadata and signature format. Do not replace these steps with an arbitrary signature over a HEX text file: MCUboot and NSIB authenticate their defined binary image formats.

| Signing identity | Host-side private key | Public verification material |
| --- | --- | --- |
| Bootloader signing | `nsib-ed25519.pem` | `BL_PUBKEY`, starting at logical KMU slot 242 |
| Application signing | `application-ed25519.pem` | `UROT_PUBKEY`, starting at logical KMU slot 226 |

These mappings correspond to the NCS 3.3.0 chained NSIB + MCUboot configuration. Each 32-byte public key occupies two physical KMU slots. The example uses a revokable development policy rather than permanently locked production keys. Provisioning is performed separately from executable image programming, with only public material sent to the target.

The scripts never automatically create a replacement private key when a signing build fails. A device provisioned with one signing identity is not interchangeable with a device provisioned with another.

## Secure Boot and the EU Cyber Resilience Act (CRA)

The [Cyber Resilience Act — Regulation (EU) 2024/2847](https://eur-lex.europa.eu/eli/reg/2024/2847/oj) establishes cybersecurity requirements for products with digital elements placed on the EU market. Its principal requirements apply from **11 December 2027**; Article 14 reporting obligations apply from **11 September 2026**.

Secure Boot is an important engineering control when developing connected products under a risk-based cybersecurity framework. It supports the objectives of Annex I by providing a foundation for firmware integrity, secure-by-default product behavior and authenticated software updates. The CRA does not specify that every product must use this particular bootloader, algorithm or hardware architecture.

| CRA reference | Engineering contribution of Secure Boot |
| --- | --- |
| Annex I, Part I, point 1 | Appropriate cybersecurity based on product risks; a protected boot chain can reduce unauthorised executable firmware risk. |
| Annex I, Part I, point 2(b) | Secure-by-default design; an authenticated boot chain can help ensure that only authorised firmware runs. |
| Annex I, Part I, point 2(c) | Security updates to address vulnerabilities; signing and verification form a foundation for trusted updates. |
| Annex I, Part II, point 7 | Secure distribution of updates; a product needs an end-to-end update mechanism as well as device-side verification. |

A complete CRA conformity approach must address product-specific risk assessment, vulnerability handling, software component inventory, security update processes, appropriate support periods, reporting obligations, technical documentation and the applicable conformity assessment. Secure Boot alone is not CRA certification, and running this development example does not demonstrate conformity of an end product.

ABTC provides embedded security, secure firmware architecture, Zephyr development and product integration services. [Contact ABTC](https://abluethinginthecloud.com/contact-us/) if you need to turn this development reference into a product-specific security design.

## Memory layout and hardware requirements

The example keeps the normal SDK CPUAPP RRAM region of 1428 KiB. It does not reclaim the separate 96 KiB reserved for CPUFLPR. No external SPI NOR or customer carrier circuitry is assumed.

| Region | Start | Size | Purpose |
| --- | --- | ---: | --- |
| NSIB / B0 | `0x000000` | 31 KiB | First-stage bootloader |
| Alignment gap | `0x007C00` | 1 KiB | Reserved |
| MCUboot S0 | `0x008000` | 48 KiB | First signed second-stage bank |
| MCUboot S1 | `0x014000` | 48 KiB | Alternate signed second-stage bank |
| Application primary | `0x020000` | 640 KiB | Executable application |
| Application secondary | `0x0C0000` | 636 KiB | Reserved for signed application update composition |
| Storage | `0x15F000` | 24 KiB | Reserved, unused by this sample |

The two application slots differ by one 4 KiB sector for MCUboot swap-using-move. Image header, signature metadata and trailer reduce the usable application size. All three images share the same memory description in [layout.dtsi](layout.dtsi), with their respective chosen code partitions selected by the application, B0 and MCUboot overlays.

The sample does not implement a firmware update transport, a bootloader update workflow or an application confirmation and rollback demonstration. The reserved slots and selected bootloader mode are architectural preparation, not a claim that those workflows have been tested.

The nRF7002 Wi-Fi companion is disabled in this application configuration to isolate the boot chain. The boot stages use the internal low-frequency RC clock and the early-stage regulator configuration; the application retains the Glaz board definition's normal regulator configuration. Consult the hardware integration documentation for your module and carrier, available through the [Glaz board support guide](../../boards/README.md).

## Project structure

```text
secure-boot/
  README.md
  CMakeLists.txt
  Doxyfile
  VERSION
  prj.conf
  app.overlay
  layout.dtsi
  sysbuild.conf
  sysbuild.cmake
  sysbuild/
    CMakeLists.txt
    b0.conf
    b0.overlay
    mcuboot.conf
    mcuboot.overlay
  src/
    main.c
  scripts/
    generate-keys.py
    sign-firmware.py
    install-firmware.py
```

The three scripts use the Python environment supplied by NCS 3.3.0. They require the SDK's west, cryptography, intelhex and PyYAML dependencies. The installer also requires Nordic nRF Util with the device command and SEGGER J-Link support.

## Quick start — three commands

The commands below use the repository's Glaz Compact revision D board configuration (`glaz_compact/nrf54l15/cpuapp`) as a concrete build example. If your module or carrier uses a different board definition, adapt the build target in `sign-firmware.py` and the corresponding board check in `install-firmware.py` together. See the [Glaz board support guide](../../boards/README.md). Select the correct hardware configuration before programming.

From the repository root, open the NCS 3.3.0 toolchain terminal and run these three commands in order. Connect exactly one J-Link to a powered, clean Glaz development module before the last command.

```powershell
cd fw/examples/secure-boot
python scripts/generate-keys.py
python scripts/sign-firmware.py
python scripts/install-firmware.py
```

| Script | Purpose | Target connection required |
| --- | --- | --- |
| [generate-keys.py](scripts/generate-keys.py) | Generate or reuse the two local Ed25519 signing identities | No |
| [sign-firmware.py](scripts/sign-firmware.py) | Build, sign and verify the firmware; prepare the installation artifacts | No |
| [install-firmware.py](scripts/install-firmware.py) | Provision public verification keys and install the complete Secure Boot firmware on the nRF54L15 using J-Link | Yes |

For the last command, follow the [installation procedure below](#3-install-the-secure-boot-firmware-on-glaz-modules-using-j-link). Do not use the normal VS Code Flash button as a substitute for the initial provisioning and installation.

### Prerequisites

1. Install Visual Studio Code, nRF Connect for VS Code, nRF Connect SDK 3.3.0 and its matching toolchain.
2. Clone this repository and configure its `fw` directory as a custom board root using the [board setup guide](../../boards/README.md).
3. Open an NCS 3.3.0 terminal. Do not mix the SDK's tools with an unrelated system Python installation.
4. Obtain a dedicated, clean, unprovisioned Glaz development target matching the selected board configuration and one compatible J-Link. Do not connect any other J-Link. Follow the [pinout and power instructions](../../boards/Glaz-Compact/README.md).

From the repository root, enter the sample:

```powershell
cd fw/examples/secure-boot
```

### 1. Generate signing keys

```powershell
python scripts/generate-keys.py
```

The script generates two independent Ed25519 private keys on the development computer. Existing keys are reused and never silently overwritten. Corresponding public PEM files are derived for verification and provisioning.

The key directory is `~/.abtc/glaz/secure-boot-dev` (on Windows, under your user profile). It is outside this repository. Restrict its permissions to the responsible developer, exclude it from uncontrolled backup/synchronisation services, and keep an appropriately protected backup. These local unencrypted development PEM files are **not a recommended production signing-key storage method**.

### 2. Build and sign the firmware

```powershell
python scripts/sign-firmware.py
```

This command performs a pristine sysbuild, including B0, MCUboot and the application. It supplies the board and DTS roots automatically and uses the signing identities generated in step 1. No debug probe is required.

The signing and packaging are carried out by the SDK's native tools as part of the build. The script does not implement its own signing format. It checks the resolved MCUboot configuration, verifies the signed application with the SDK's imgtool, checks the signed-image addresses and constructs a runtime-only Intel HEX image. Any implicit erased bytes within signed image spans are made explicit so that programming does not depend on unspecified previous bytes.

The script also generates a local KMU provisioning description in dry-run mode, checks that the public verification material matches the signing keys and that boot metadata refers to the intended MCUboot banks. A failed build or failed check does not produce a valid installation manifest.

Important outputs under `build-secure-boot/`:

| File | Purpose |
| --- | --- |
| `b0/zephyr/zephyr.bin` | First-stage bootloader |
| `signed_by_b0_mcuboot.hex` | NSIB-authenticated MCUboot S0 image |
| `signed_by_b0_mcuboot_s1_variant.hex` | NSIB-authenticated MCUboot S1 image |
| Application image directory: `zephyr/zephyr.signed.bin`, `zephyr/zephyr.signed.hex` | Signed primary application |
| `runtime.hex` | Combined internal RRAM runtime image |
| `app_provision.hex` | Separate UICR boot metadata |
| `keyfile.json` | Public verification-key provisioning description |
| `install-manifest.json` | Artifact SHA-256 integrity record for local first installation |

The manifest is a local consistency check, not a signature or a replacement for a secure distribution channel. Generated files and development keys must not be committed. A successful host build is necessary but does not prove that the physical device will execute the authenticated chain.

### 3. Install the Secure Boot firmware on Glaz Modules using J-Link

The [`install-firmware.py`](scripts/install-firmware.py) script performs the complete **first installation** of the authenticated NSIB / MCUboot / Zephyr application chain. It is the programming step after generating the signing keys and successfully building the signed firmware. No additional manual programming or key provisioning command is necessary.

#### Connect the hardware and check the tools

1. Use a dedicated, clean, unprovisioned Glaz development module matching the selected build configuration. Do not use a production device or a target containing credentials, firmware or data that must be preserved.
2. Connect one SEGGER J-Link to the development carrier's SWD interface: SWDIO, SWDCLK, GND, target voltage reference and nRESET as supported by the carrier. Power the module correctly; the J-Link voltage reference is not a target power supply. Consult the [Glaz Compact pinout and hardware integration guide](../../boards/Glaz-Compact/README.md).
3. Disconnect all other J-Link probes. The script automatically checks that exactly one supported J-Link device is connected; there is no serial-number selection argument.
4. Open the NCS 3.3.0 toolchain terminal. Make sure that Nordic nRF Util, its device command and SEGGER J-Link support are installed. To check probe discovery without programming anything, run:

```powershell
nrfutil device list --traits jlink
```

The installer expects the list to report exactly one supported device.

#### Run the installation script

After completing steps 1 and 2 of the Quick start, run from the `fw/examples/secure-boot` directory:

```powershell
python scripts/install-firmware.py
```

No command-line arguments are required. The installer locates the artifacts in its own `build-secure-boot/` directory, independently of any VS Code build configuration. In particular, it uses:

| Installation input | Purpose |
| --- | --- |
| `install-manifest.json` | Board identity and expected SHA-256 digests of the three installation inputs |
| `app_provision.hex` | UICR boot metadata for the authenticated bootloader banks |
| `keyfile.json` | Public Ed25519 verification-key provisioning description |
| `runtime.hex` | Combined executable RRAM image: B0, both signed MCUboot banks and the signed primary application |

The script first verifies the artifact hashes, checks that the target is identified as nRF54L15 and checks that erase protection is reported as disabled. These checks do not prove that the target is clean or unprovisioned; that remains a prerequisite.

The script asks for explicit confirmation before writing persistent data:

```text
Type INSTALL to confirm the dedicated clean DEV target:
```

Type `INSTALL` and press Enter. Any other input cancels the installation before persistent writes begin.

#### What the script installs

After confirmation, the installer performs these operations in sequence:

| Order | Operation |
| --- | --- |
| 1 | Halt the target through J-Link. |
| 2 | Program the UICR boot metadata from `app_provision.hex`. |
| 3 | Provision the public verification keys from `keyfile.json` into the nRF54L15 KMU. |
| 4 | Program the complete executable firmware from `runtime.hex` into internal RRAM. |
| 5 | Reset the target using the reset pin so execution starts through the authenticated boot chain. |

The two programming operations use read-back verification, without automatic chip erase or intermediate reset. The installer uses Nordic nRF Util's device interface with the single J-Link. Private signing keys remain on the host.

On successful completion, the script prints:

```text
Programming completed. Open RTT and verify the running application.
Programming success alone is not proof of authenticated execution.
```

Proceed to the RTT check below.

> **First installation only.** This is not a general firmware-update or recovery script. It deliberately does not perform erase/recover, replace an existing trust root, or enable permanent protection. If any programming or provisioning operation fails, stop and inspect the target state before retrying. Persistent boot metadata and public keys may already have been written. Do not blindly rerun the installer on an already provisioned device.

### Observe the result

Open a SEGGER RTT terminal for the connected development target. The application emits:

```text
Glaz Secure Boot example: application started
Glaz Secure Boot: application running
Glaz Secure Boot: application running
```

The heartbeat repeats every five seconds. This is a functional indicator that the application runs. For security validation, independently record that the intended bootloaders executed, that their resolved configuration enables signature checking, and that unauthorised images are rejected in a controlled test.

## Build from Visual Studio Code

The same project can be opened as an existing nRF Connect application:

1. Run the key generation script first.
2. Open `fw/examples/secure-boot` as the application in the nRF Connect extension.
3. Select NCS 3.3.0 and the custom board `glaz_compact/nrf54l15/cpuapp`.
4. Enable **sysbuild**.
5. Specify an application build directory and the absolute `fw` folder as both `BOARD_ROOT` and `DTS_ROOT`.
6. Use a pristine build and inspect the generated image domains.

The custom sysbuild entry resolves the same local signing identities as the command-line script. VS Code compilation therefore produces the authenticated multi-image build, not a separate unsecured project. For initial installation use the [three-script workflow above](#quick-start--three-commands), including [install-firmware.py](scripts/install-firmware.py), rather than the normal Flash button; the Flash button alone does not establish the public-key provisioning state required by this example. The signing script builds its own fixed local output directory so the installation input is unambiguous.

## Source quality and Doxygen API documentation

The ABTC-authored C source follows **MISRA-C-friendly** conventions: documented interfaces, explicit Boolean conditions, scoped declarations, single-return functions where applicable, explicit treatment of status values, and no application-level dynamic allocation or `goto`. The source uses Zephyr's native registration macros, `printk`, atomic APIs and work queues. These are framework interfaces, not evidence that the SDK or the complete firmware meets all MISRA rules. The constant startup condition and intentional perpetual heartbeat are deliberate features of the respective examples.

This is not a MISRA-C compliance claim. Formal compliance requires a declared MISRA edition, a suitable checker, configured build analysis, review of the SDK integration and an approved deviation record. The example uses Doxygen file headers, documented function contracts, parameter descriptions, return-value semantics and documented file-scope objects. CMake, Kconfig, Devicetree and version files also include attribution headers while retaining their native syntax.

Generate the C and Python API documentation with [Doxygen](https://www.doxygen.nl/) from the example directory. From the repository root:

```powershell
cd fw/examples/secure-boot
doxygen Doxyfile
```

Open `docs/doxygen/html/index.html`. The Doxyfile includes both the firmware source and the three development scripts; generated files are excluded from Git. The C style review applies to C source, not Python, Devicetree, CMake or Kconfig.

## Verification and production considerations

The appropriate validation objective is **authenticated execution**, not just a successful build, programmer status or application log. A product validation campaign should demonstrate the expected boot chain with correct keys, rejection of corrupted or unauthorised images on a sacrificial development target, behaviour after interrupted updates, and controlled recovery without violating the product security policy. Use the SDK's host verification tools before any target-side negative testing.

This sample intentionally does not implement a production lock policy. In particular:

- SWD/debug access remains available. A development system with a replaceable B0 must not be represented as a tamper-resistant root of trust.
- No permanent BOOTCONF write lock is applied; full runtime write protection of MCUboot is not claimed.
- The NSIB monotonic version-counter configuration is enabled for its authenticated boot stage. Application anti-rollback enforcement remains disabled for this development sample.
- Device firmware update transport, version management, signed update distribution, application confirmation/reversion policy, key rotation and revocation ceremonies are outside the demonstrated workflow.
- Private development signing keys are locally stored PEM files; production signing should use a controlled release process, appropriate protected key storage and audited access.
- Neither confidentiality of firmware nor protection of runtime application data is established by Secure Boot.

Before production, define the product threat model, hardware/debug lifecycle, recovery and update policy, signing-key governance, anti-rollback policy and required regulatory evidence. Use appropriate hardware and software tests to verify the complete configuration before applying any irreversible protection setting.

**Validation status:** the example was adapted from an existing NCS 3.3.0 secure boot integration and cross-checked against the pinned SDK configuration, memory geometry and public-key provisioning interfaces. This standalone Glaz example has not yet been compiled in the managed NCS environment or demonstrated on physical hardware. The commands and expected output are the intended procedure, not recorded test results.

## Troubleshooting

| Problem | Check |
| --- | --- |
| Custom board not found | Register `fw` as Board Root and confirm SDK 3.3.0. See the [board guide](../../boards/README.md). |
| Signing key missing | Run the key-generation script once from the same user account as the SDK build. |
| Missing sysbuild domains or signed images | Ensure sysbuild is enabled and use the exact SDK version. Inspect the first build error instead of bypassing checks. |
| Host preflight rejects an artifact | Do not flash. Review the resolved configuration, signatures, generated layout or provisioning metadata. |
| Multiple probes or unexpected device type | Disconnect all other probes, then check wiring and target identity. |
| Provisioning fails | Stop. Do not automatically recover or retry on a data-bearing target. Verify the device state and contact ABTC if needed. |
| No RTT output | Verify power, selected RTT session and the boot chain. Programming completion is not proof of authenticated execution. |

## Technical references and support

- [Nordic nRF Connect SDK v3.3.0 bootloader documentation](https://github.com/nrfconnect/sdk-nrf/tree/v3.3.0/doc/nrf/app_dev/bootloaders_dfu)
- [Nordic nRF Connect SDK v3.3.0 provisioning command](https://github.com/nrfconnect/sdk-nrf/blob/v3.3.0/scripts/west_commands/ncs_provision.py)
- [MCUboot documentation](https://docs.mcuboot.com/)
- [Zephyr sysbuild documentation](https://docs.zephyrproject.org/latest/build/sysbuild/index.html)
- [Regulation (EU) 2024/2847 — Cyber Resilience Act](https://eur-lex.europa.eu/eli/reg/2024/2847/oj)
- [Glaz module family](https://abluethinginthecloud.com/modules/)
- [ABTC embedded firmware engineering](https://abluethinginthecloud.com/services/firmware-development/)
- [Contact ABTC](https://abluethinginthecloud.com/contact-us/)

Copyright © 2026 A Blue Thing In The Cloud S.L.U. This example retains the [ABTC proprietary rights notice](../../LICENSES/LicenseRef-ABTC-Proprietary.txt). Nordic, Zephyr and MCUboot components remain subject to their own licences.

**A Blue Thing In The Cloud — When Technology Becomes Art**
