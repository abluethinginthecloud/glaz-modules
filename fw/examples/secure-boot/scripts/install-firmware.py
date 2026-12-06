## @file
# @brief Install the authenticated firmware chain on one dedicated, clean Glaz development device.
# @author Javier Longares Abaiz
# @par Contact
# j.longares@abluethinginthecloud.com
# @par Website
# https://abluethinginthecloud.com/
# Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
# SPDX-License-Identifier: LicenseRef-ABTC-Proprietary

"""First installation on one dedicated, clean Glaz Compact DEV target."""
from pathlib import Path
import hashlib
import json
import re
import subprocess

## @brief Directory containing signed-build installation artifacts.
BUILD = Path(__file__).resolve().parents[1] / "build-secure-boot"
## @brief nRF Util device filter selecting J-Link probes.
TRAITS = ["--traits", "jlink"]
## @brief Programming policy: no erase, read-back verification, no intermediate reset.
OPTIONS = "chip_erase_mode=ERASE_NONE,verify=VERIFY_READ,reset=RESET_NONE"


## @brief Abort if an installation prerequisite is not satisfied.
# @param condition Condition to evaluate.
# @param message Failure diagnostic.
# @return None.
# @exception SystemExit if the condition is false.
def require(condition, message):
    if not condition:
        raise SystemExit(message)


## @brief Execute a local Nordic nRF Util command.
# @param args Executable and command arguments.
# @param capture Capture standard output when true.
# @return Command standard output when captured, otherwise None.
# @exception subprocess.CalledProcessError on command failure.
def run(*args, capture=False):
    result = subprocess.run([str(x) for x in args], check=True, text=True,
                            stdout=subprocess.PIPE if capture else None)
    return result.stdout


## @brief Require exactly one local supported J-Link device.
# @return None.
# @exception SystemExit if the probe count is not exactly one.
def one_probe():
    output = run("nrfutil", "device", "list", *TRAITS, capture=True)
    require(re.search(r"(?im)^\s*Found\s+1\s+supported devices?\s*$", output),
            "Connect exactly one J-Link and disconnect every other probe.")


## @brief Execute a command on the single detected J-Link target.
# @param command nRF Util device subcommand.
# @param args Additional command arguments.
# @param capture Capture standard output when true.
# @return Captured standard output or None.
# @exception SystemExit on failed probe checks; subprocess.CalledProcessError on command failure.
def target(command, *args, capture=False):
    # No serial-number arguments or interactive probe selection.
    one_probe()
    return run("nrfutil", "device", command, *TRAITS, *args, capture=capture)


## @brief Verify local artifacts and perform explicitly confirmed first installation.
# @return None. Prints a completion message after programming and reset.
# @exception SystemExit or propagated tool/filesystem error on failed preflight or programming.
def main():
    manifest_path = BUILD / "install-manifest.json"
    require(manifest_path.is_file(), "Run scripts/sign-firmware.py first.")
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    require(manifest.get("board") == "glaz_compact/nrf54l15/cpuapp",
            "Wrong board in installation manifest.")
    expected = {"runtime.hex", "app_provision.hex", "keyfile.json"}
    require(set(manifest.get("files", {})) == expected, "Unexpected artifact manifest.")
    for name, digest in manifest["files"].items():
        require(hashlib.sha256((BUILD / name).read_bytes()).hexdigest() == digest,
                f"Artifact changed after signing/preflight: {name}")

    info = target("device-info", capture=True)
    require("nrf54l15" in info.lower(), "Expected an nRF54L15 target.")
    state = target("protection-get", capture=True)
    require(re.search(r"(?im)^\s*erase protection:\s*false\b", state),
            "Target protection state does not match this DEV example.")
    print("FIRST INSTALLATION ONLY: use a dedicated, clean, unprovisioned Glaz Compact.")
    print("This operation replaces firmware and provisions persistent boot metadata/public keys.")
    print("Never use a production or data-bearing device. No erase/recover is performed.")
    require(input("Type INSTALL to confirm the dedicated clean DEV target: ").strip() == "INSTALL",
            "Cancelled before any persistent write.")

    target("halt")
    # Install boot metadata and public trust anchors before the executable chain.
    target("program", "--firmware", BUILD / "app_provision.hex", "--options", OPTIONS)
    target("x-provision-keys", "--key-file", BUILD / "keyfile.json")
    target("program", "--firmware", BUILD / "runtime.hex", "--options", OPTIONS)
    target("reset", "--reset-kind=RESET_PIN")
    print("Programming completed. Open RTT and verify the running application.")
    print("Programming success alone is not proof of authenticated execution.")


if __name__ == "__main__":
    main()
