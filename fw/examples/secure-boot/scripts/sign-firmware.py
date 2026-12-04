## @file
# @brief Build, sign and preflight a Glaz Secure Boot image without accessing hardware.
# @author Javier Longares Abaiz
# @par Contact
# j.longares@abluethinginthecloud.com
# @par Website
# https://abluethinginthecloud.com/
# Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
# SPDX-License-Identifier: LicenseRef-ABTC-Proprietary

"""Build, sign and preflight a Glaz Secure Boot image; no hardware access."""
from pathlib import Path
import hashlib
import json
import subprocess
import struct
import sys

from cryptography.hazmat.primitives import serialization
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
from intelhex import IntelHex
import yaml

## @brief Secure Boot application directory.
APP = Path(__file__).resolve().parents[1]
## @brief Repository firmware root.
FW = APP.parents[1]
## @brief Dedicated build and installation-artifact directory.
BUILD = APP / "build-secure-boot"
## @brief Local development signing-key directory outside Git.
KEYS = Path.home() / ".abtc" / "glaz" / "secure-boot-dev"
## @brief Current Glaz Compact CPUAPP board target.
BOARD = "glaz_compact/nrf54l15/cpuapp"


## @brief Execute an SDK command, raising an error on failure.
# @param args Command and arguments; each converted to a string.
# @return None.
# @exception subprocess.CalledProcessError if the SDK command fails.
def run(*args):
    subprocess.run([str(x) for x in args], check=True)


## @brief Abort if a required condition is false.
# @param condition Condition to evaluate.
# @param message Diagnostic emitted on failure.
# @return None.
# @exception SystemExit if the condition is false.
def require(condition, message):
    if not condition:
        raise SystemExit(message)


## @brief Calculate a SHA-256 digest of a local artifact.
# @param path Path to the artifact.
# @return Lowercase hexadecimal SHA-256 digest.
# @exception OSError if the artifact cannot be read.
def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


## @brief Read and validate an Intel HEX image within a permitted address range.
# @param path Path to the Intel HEX file.
# @param lo Inclusive lower address bound.
# @param hi Exclusive upper address bound.
# @param pad Materialize erased bytes inside the populated span if true.
# @return IntelHex object containing the validated image.
# @exception SystemExit if the image is empty or outside its allowed range; parser errors propagate.
def read_image(path, lo, hi, pad=False):
    image = IntelHex(str(path))
    addresses = image.addresses()
    require(bool(addresses) and lo <= addresses[0] <= addresses[-1] < hi,
            f"Missing or out-of-range data in {path.name}")
    if pad:
        # ERASE_NONE does not clear sparse HEX holes. Materialise erased bytes
        # only within the signed span, preserving the actual signed bytes.
        image.padding = 0xFF
        return IntelHex(dict(zip(range(addresses[0], addresses[-1] + 1),
                                 image.tobinarray(start=addresses[0], end=addresses[-1]))))
    return image


## @brief Build the authenticated image chain, verify artifacts and generate the installation manifest.
# @return None. Writes reviewed installation artifacts after host-side preflight.
# @exception SystemExit or a propagated tool, file or parsing error if validation fails.
def main():
    key_paths = [KEYS / name for name in ("nsib-ed25519.pem", "application-ed25519.pem")]
    publics = []
    for path in key_paths:
        require(path.is_file(), "Run scripts/generate-keys.py first.")
        key = serialization.load_pem_private_key(path.read_bytes(), password=None)
        require(isinstance(key, Ed25519PrivateKey), f"Invalid key type: {path}")
        public = path.with_suffix(".pub.pem")
        public.write_bytes(key.public_key().public_bytes(
            serialization.Encoding.PEM, serialization.PublicFormat.SubjectPublicKeyInfo))
        publics.append(public)
    require(publics[0].read_bytes() != publics[1].read_bytes(),
            "Use independent keys for the two boot stages.")

    BUILD.mkdir(exist_ok=True)
    # A previous successful build must never authorise a failed new build.
    (BUILD / "install-manifest.json").unlink(missing_ok=True)
    run("west", "build", "--sysbuild", "--pristine=always", "--board", BOARD,
        "--build-dir", BUILD, APP, "--",
        f"-DBOARD_ROOT={FW.as_posix()}", f"-DDTS_ROOT={FW.as_posix()}")

    domains = yaml.safe_load((BUILD / "domains.yaml").read_text(encoding="utf-8"))
    app_name = domains["default"]
    image_dirs = {d["name"]: Path(d["build_dir"]) for d in domains["domains"]}
    app_zephyr = image_dirs[app_name] / "zephyr"
    b0_zephyr = image_dirs["b0"] / "zephyr"
    mcuboot_zephyr = image_dirs["mcuboot"] / "zephyr"

    ## @brief Read resolved Zephyr Kconfig lines of a child image.
    # @param directory Child image Zephyr output directory.
    # @return Set of configuration lines.
    # @exception OSError if the configuration cannot be read.
    def config(directory):
        return set((directory / ".config").read_text(encoding="utf-8").splitlines())

    mcuboot_config = config(mcuboot_zephyr)
    for symbol in ("CONFIG_BOOT_SIGNATURE_TYPE_ED25519=y",
                   "CONFIG_BOOT_SIGNATURE_USING_KMU=y",
                   "CONFIG_BOOT_VALIDATE_SLOT0=y",
                   "CONFIG_NCS_BOOT_SIGNATURE_KMU_BASE_SLOT=226"):
        require(symbol in mcuboot_config, f"Unexpected MCUboot configuration: {symbol}")
    require("CONFIG_BOOTLOADER_MCUBOOT=y" in config(app_zephyr),
            "Application is not configured for MCUboot.")

    # Verify the application signature with the SDK's own pinned imgtool.
    west_top = Path(subprocess.check_output(["west", "topdir"], text=True).strip())
    imgtool = west_top / "bootloader" / "mcuboot" / "scripts" / "imgtool.py"
    signed_app = app_zephyr / "zephyr.signed.bin"
    run(sys.executable, imgtool, "verify", "-k", publics[1], signed_app)
    signed_hex = read_image(app_zephyr / "zephyr.signed.hex", 0x20000, 0xC0000)
    require(signed_hex.minaddr() == 0x20000 and
            bytes(signed_hex.tobinarray()) == signed_app.read_bytes(),
            "Signed application HEX/BIN mismatch.")

    # Reconstruct the runtime HEX from the actual signed sysbuild outputs.
    # B0 is at reset address 0. No UICR or external data belongs in runtime.hex.
    b0 = (b0_zephyr / "zephyr.bin").read_bytes()
    require(0 < len(b0) <= 0x7C00, "B0 exceeds its root partition.")
    runtime = IntelHex()
    runtime.frombytes(b0, offset=0)
    for path, lo, hi, pad in (
        (BUILD / "signed_by_b0_mcuboot.hex", 0x8000, 0x14000, True),
        (BUILD / "signed_by_b0_mcuboot_s1_variant.hex", 0x14000, 0x20000, True),
        (app_zephyr / "zephyr.signed.hex", 0x20000, 0xC0000, True),
    ):
        runtime.merge(read_image(path, lo, hi, pad), overlap="error")
    # The secondary application slot must remain unused for first installation.
    runtime_path = BUILD / "runtime.hex"
    runtime.write_hex_file(str(runtime_path))
    require(IntelHex(str(runtime_path)).todict() == runtime.todict(),
            "Runtime HEX round-trip mismatch.")

    # Boot metadata is separate from application RRAM. Refuse a bootconf HEX,
    # unexpected address ranges or missing UICR boot-storage data.
    require(not (BUILD / "bootconf.hex").exists(), "Unexpected BOOTCONF image.")
    provision = BUILD / "app_provision.hex"
    metadata = read_image(provision, 0x00FFD500, 0x00FFD960)
    addresses = metadata.addresses()
    require(addresses == list(range(0x00FFD530, 0x00FFD5D8)),
            "Unexpected NCS 3.3.0 boot-metadata range.")
    s0, s1, count = struct.unpack_from("<III", metadata.tobinstr())
    require((s0, s1, count) == (0x8000, 0x14000, 1),
            "Boot metadata does not match the two MCUboot banks.")

    # Generate only the public-key provisioning description, without hardware.
    keyfile = BUILD / "keyfile.json"
    keyfile.unlink(missing_ok=True)
    for public, name in zip(publics, ("BL_PUBKEY", "UROT_PUBKEY")):
        run("west", "ncs-provision", "upload", "--key", public, "--keyname", name,
            "--policy", "revokable", "--soc", "nrf54l15",
            "--build-dir", BUILD, "--dry-run")
    description = json.loads(keyfile.read_text(encoding="utf-8"))
    require(description.get("version") == 0 and
            len(description.get("keyslots", [])) == 2, "Unexpected KMU keyfile.")
    expected_keys = {}
    for path, slot in zip(publics, (242, 226)):
        key = serialization.load_pem_public_key(path.read_bytes())
        expected_keys[slot] = key.public_bytes(
            serialization.Encoding.Raw, serialization.PublicFormat.Raw)
    for item in description["keyslots"]:
        metadata = bytes.fromhex(item["metadata"].removeprefix("0x"))
        require(len(metadata) == 28, "Invalid KMU metadata length.")
        kind, bits, lifetime, usage, alg, alg2, key_id, reserved = struct.unpack(
            "<hhIIIIII", metadata)
        require((kind, bits, lifetime, usage, alg, alg2, reserved) ==
                (0x4142, 255, 0x804E4B02, 0x2800, 0x06000800, 0, 0),
                "Expected revokable, verify-only Ed25519 public key metadata.")
        slot = key_id & 0xFF
        require(((key_id >> 12) & 0xF) == 3 and slot in expected_keys,
                "Unexpected KMU slot or key scheme.")
        require(bytes.fromhex(item["value"].removeprefix("0x")) == expected_keys.pop(slot),
                "Provisioning key does not match signing identity.")
    require(not expected_keys, "Missing verification key.")
    require(runtime.addresses()[0] == 0 and runtime.maxaddr() < 0xC0000,
            "Unexpected runtime address range.")

    manifest = {
        "board": BOARD,
        "files": {p.name: digest(p) for p in (runtime_path, provision, keyfile)},
        "public_keys_sha256": [digest(p) for p in publics],
    }
    (BUILD / "install-manifest.json").write_text(json.dumps(manifest, indent=2) + "\n",
                                                encoding="utf-8")
    print("PASS: signed build and host-side artifact preflight.")
    print("No target was accessed. Run scripts/install-firmware.py for first installation.")


if __name__ == "__main__":
    main()
