# Contributing to Glaz Modules

Thank you for helping improve Glaz Modules, the wireless embedded platform developed by [A Blue Thing In The Cloud (ABTC)](https://abluethinginthecloud.com/).

We welcome constructive technical discussions, reproducible bug reports, documentation corrections and focused improvements to our nRF54L15, Zephyr RTOS and nRF Connect SDK examples.

## Choose the right channel

| Topic | Where to start |
| --- | --- |
| General technical questions, ideas and project experiences | [Discussions](https://github.com/abluethinginthecloud/glaz-modules/discussions) |
| Reproducible firmware, build or documentation bugs | [Issues](https://github.com/abluethinginthecloud/glaz-modules/issues/new/choose) |
| A proposed code or documentation improvement | A pull request from your own fork |
| Suspected security vulnerabilities | [Private reporting instructions](SECURITY.md) |
| Development kits, commercial licensing or engineering services | [Contact ABTC](https://abluethinginthecloud.com/contact-us/) |

Use English for technical communication whenever possible so that the documentation remains accessible to the international community. Please follow our [Code of Conduct](CODE_OF_CONDUCT.md).

## Repository ownership and contribution workflow

ABTC maintains the official repository. Public participation does not require write access to it.

1. Search existing discussions, issues and pull requests before starting work.
2. For a substantial feature, architecture change or new example, discuss the proposal first. Small, well-scoped fixes may be submitted directly as a pull request.
3. Fork the repository and create a descriptive topic branch **in your own fork**.
4. Keep your change focused, retain existing copyright and attribution notices, and update the applicable documentation.
5. Build and test the change against the documented SDK and hardware configuration wherever practical.
6. Open a pull request targeting the official `main` branch, completing the provided template.
7. Respond to review comments and make revisions in your fork.

Only ABTC-authorized maintainers may integrate changes into the official repository or create branches there. A pull request is a proposal, not a guarantee of acceptance. ABTC may request changes, defer, decline or close submissions that do not fit the repository's technical or commercial scope.

Please avoid unrelated refactors, mass formatting changes, automated bulk submissions and changes to firmware or hardware behaviour that are not explained in the pull request.

## Firmware and hardware conventions

The examples are designed to solve practical embedded product-development problems. Prefer small, independent applications that demonstrate a complete workflow rather than reproducing a vendor sample without added value.

- Follow the example's documented nRF Connect SDK version (currently NCS 3.3.0 for the existing examples) and use the correct board, module and carrier configuration.
- Keep hardware-specific settings in Devicetree, Kconfig and board configuration where appropriate. Avoid hard-coded part numbers, capacities and GPIOs in portable application logic unless the hardware requires them.
- Use MISRA-C-friendly conventions in ABTC-authored C source: explicit Boolean conditions, appropriate types, documented assumptions, clear ownership, deliberate return-value handling and readable control flow.
- Document public APIs, internal helpers, callbacks and significant state with Doxygen. Include parameter descriptions, return contracts and relevant concurrency or lifetime constraints.
- Preserve the original ABTC file header, copyright and SPDX notice. Identify your own authorship where appropriate; do not replace the original author's attribution.
- Keep new external dependencies minimal and document their licences and required SDK versions.
- Do not silently change flash partition layouts, boot policy, key provisioning or update behaviour. Explain compatibility and migration implications.

The repository uses MISRA-C-friendly source conventions; it does not claim formal MISRA compliance. Do not claim compliance, security certification or hardware validation without supporting evidence.

## Documentation requirements for new examples

Each new example should contain a self-contained English README under [fw/examples](fw/examples/README.md), covering:

- A descriptive title using **on Glaz Modules**, not a single module name unless the example genuinely applies only to that hardware.
- The Glaz family image and an explicit compatibility table for UltraCompact, Compact and BIG, including any external carrier or peripheral requirements.
- The engineering problem, architecture, prerequisites, setup, exact build and test commands, expected observations and troubleshooting.
- Relevant limitations, validation status and production considerations.
- Doxygen generation instructions and links to the relevant official technical references.

Module compatibility is based on hardware capabilities, not the availability of a dedicated board definition in this repository. Distinguish expected results from actual measured results. Update the example catalogue and root README when introducing a new example.

## Testing and review evidence

Include the actual SDK/toolchain version, board target, hardware revision, build command and test results. For hardware-dependent changes, provide reproducible observations such as sanitized RTT logs, measurements or concise test reports. If physical hardware was unavailable, state that explicitly rather than claiming that a test passed.

For updates, bootloaders or persistence changes, consider image compatibility, interrupted operations and recovery on dedicated test hardware. Do not test on production devices or devices containing data you need to preserve.

Do not commit generated build directories, private keys, credentials, signing artifacts, customer firmware, confidential schematics, personal information or proprietary material belonging to third parties.

AI-assisted contributions are welcome when the contributor understands and takes responsibility for the submitted code and verifies its behaviour. Do not submit generated claims, fabricated results, mass-produced issues or code that you cannot explain.

## Licensing and contributor rights

Read the [repository rights notice](LICENSE) and applicable file-level terms before submitting changes. This is a publicly visible proprietary repository, not a generally licensed open-source project. The GitHub contribution workflow does not confer unrelated commercial reuse or redistribution rights.

Submit only material that you own or have the necessary permission to contribute. By submitting a pull request, you confirm that ABTC may review the proposed material and that you have the right to make it available under the applicable GitHub and repository terms. If a separate contribution agreement or licensing clarification is necessary for incorporation and maintenance, ABTC will address it before acceptance. No copyright assignment is implied.

If you wish to reuse the firmware in your own development or commercial product, contact ABTC to establish the applicable permission.

## Contact

A Blue Thing In The Cloud · Valencia, Spain

Website: https://abluethinginthecloud.com/

Technical and licensing contact: [j.longares@abluethinginthecloud.com](mailto:j.longares@abluethinginthecloud.com)

**When Technology Becomes Art**
