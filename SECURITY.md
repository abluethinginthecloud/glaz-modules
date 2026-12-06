# Security Policy — Glaz Modules

A Blue Thing In The Cloud (ABTC) welcomes responsible, coordinated disclosure of security issues affecting the Glaz Modules repository.

## Scope and supported configurations

This policy covers ABTC-authored firmware examples, board support and documentation in this repository. Start from the current `main` revision and the SDK version documented by the affected example. Include the exact affected commit or release if known.

Development examples may deliberately demonstrate individual mechanisms without production hardening. In particular, the unsigned BLE FOTA examples document their lack of firmware authentication and authenticated management access. These known, documented limitations are not claims of production security.

For vulnerabilities in Nordic Semiconductor, Zephyr, MCUboot or other upstream projects, report to the applicable upstream security team as well where appropriate. For issues affecting a deployed customer product, contact the responsible product vendor through its private security channel.

## Report privately

**Do not open a public issue, Discussion or pull request containing an undisclosed vulnerability, credentials or sensitive technical details.**

Use GitHub's [private vulnerability reporting](https://github.com/abluethinginthecloud/glaz-modules/security/advisories/new) if it is enabled. Otherwise contact:

**[j.longares@abluethinginthecloud.com](mailto:j.longares@abluethinginthecloud.com)**

Suggested email subject: `[Glaz Security] Brief description`.

Include:

- Affected example, source revision, SDK version, module and hardware configuration.
- A concise description of the affected security property and potential impact.
- Relevant prerequisites and reproducible evidence from hardware or systems you are authorized to test.
- Suggested mitigation, if available.
- Whether the issue is already public and how we can contact you.

Please redact secrets, personal information, customer information and unrelated logs. Arrange a secure transfer method with ABTC before sending sensitive attachments.

## Coordinated disclosure

ABTC will assess reports and coordinate remediation and disclosure as appropriate. Please allow a reasonable opportunity to investigate before publishing sensitive details. We welcome discussion of an appropriate disclosure schedule.

This policy does not promise a response or resolution deadline, a paid bounty, continuing support for every revision or authorization to test third-party systems. It does not restrict lawful reporting obligations.

## Production use

Review the specific example's security assumptions and validation status. Secure Boot, authenticated updates, key management, debug lifecycle, access control and recovery require product-specific design and verification. Publication of a sample does not establish compliance with MISRA-C, the EU Cyber Resilience Act or other standards.

Website: https://abluethinginthecloud.com/
