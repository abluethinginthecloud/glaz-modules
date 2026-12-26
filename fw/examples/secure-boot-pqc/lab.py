# Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
# SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
"""Offline development keys and single-slot hybrid packaging for Glaz."""
import argparse
import hashlib
import os
from pathlib import Path
import struct
from cryptography.hazmat.primitives import serialization as ser
from cryptography.hazmat.primitives.asymmetric import ed25519, mldsa
from intelhex import IntelHex

BOOT_LIMIT = 62 * 1024  # nRF54L combined RRAMC regions, see layout.dtsi
BASE = 0x40000
SLOT = 0x100000
SIG = 3309
CONTEXT = b"ABTC-GLAZ-NRF54L15-MCUBOOT-V1"


def check(ok, reason):
    if not ok:
        raise ValueError(reason)


def init(home):
    home = home.resolve()
    example = Path(__file__).resolve().parent
    check(not home.is_relative_to(example) and
          not any((d / ".git").exists() for d in (home, *home.parents)),
          "Store lab keys outside any Git checkout")
    home.mkdir(mode=0o700, parents=True, exist_ok=True)
    ed = ed25519.Ed25519PrivateKey.generate()
    pq = mldsa.MLDSA65PrivateKey.generate()
    pub = pq.public_key().public_bytes_raw()
    header = "static const unsigned char glaz_pk[] = {\n"
    for i in range(0, len(pub), 16):
        header += "    " + ", ".join(str(b) for b in pub[i:i+16]) + ",\n"
    files = {
        "ed25519.pem": ed.private_bytes(ser.Encoding.PEM, ser.PrivateFormat.PKCS8,
                                       ser.NoEncryption()),
        "ml65.seed": pq.private_bytes_raw(),
        "glaz_pub.h": (header + "};\n").encode("ascii"),
    }
    check(not any((home / n).exists() for n in files), "Lab keys already exist")
    for name, data in files.items():
        with os.fdopen(os.open(home / name, os.O_CREAT | os.O_EXCL | os.O_WRONLY |
                               getattr(os, "O_BINARY", 0), 0o600), "wb") as out:
            out.write(data)
    print("Created local lab keys. ML-DSA-65 public key SHA256:",
          hashlib.sha256(pub).hexdigest())


def keys(home):
    ed = ser.load_pem_private_key((home / "ed25519.pem").read_bytes(), password=None)
    check(isinstance(ed, ed25519.Ed25519PrivateKey), "Expected Ed25519")
    pq = mldsa.MLDSA65PrivateKey.from_seed_bytes((home / "ml65.seed").read_bytes())
    return ed.public_key(), pq


def prefix_length(data, ed):
    check(32 <= len(data) <= SLOT, "Invalid slot size")
    magic, _, hdr, prot, size, flags = struct.unpack_from("<IIHHII", data)
    check(magic == 0x96F3B83D and hdr >= 32 and size >= 8 and flags == 0,
          "Expected a normal MCUboot XIP image")
    body_end = hdr + size
    off = body_end + prot
    check(off + 4 <= len(data), "Truncated image")
    if prot:
        check(prot >= 4 and struct.unpack_from("<HH", data, body_end) == (0x6908, prot),
              "Invalid protected TLVs")
    tag, length = struct.unpack_from("<HH", data, off)
    end = off + length
    check(tag == 0x6907 and length >= 4 and end <= len(data) and end + SIG <= SLOT,
          "Invalid TLVs or insufficient room for ML-DSA-65")
    digest = hashlib.sha256(data[:off]).digest()
    tlvs = {}
    pos = off + 4
    while pos < end:
        check(pos + 4 <= end, "Truncated TLV")
        kind, n = struct.unpack_from("<HH", data, pos)
        pos += 4
        check(pos + n <= end and kind not in tlvs, "Malformed or duplicate TLV")
        tlvs[kind] = data[pos:pos+n]
        pos += n
    check(tlvs.get(0x10) == digest and len(tlvs.get(0x24, b"")) == 64,
          "Expected SHA-256 and Ed25519")
    ed.verify(tlvs[0x24], digest)
    return end


def seal(data, ed, pq):
    end = prefix_length(data, ed)
    check(all(b == 0xff for b in data[end:]), "Unexpected data after MCUboot TLVs")
    prefix = data[:end]
    sig = pq.sign(prefix, context=CONTEXT)
    check(len(sig) == SIG, "Wrong signature size")
    pq.public_key().verify(sig, prefix, context=CONTEXT)
    return prefix + sig


def package(home, build):
    ed, pq = keys(home)
    boot = build / "mcuboot" / "zephyr"
    conf = (boot / ".config").read_text(encoding="utf-8").splitlines()
    for symbol in ("BOOT_GO_HOOKS", "BOOT_VALIDATE_SLOT0", "SINGLE_APPLICATION_SLOT",
                   "BOOT_SIGNATURE_TYPE_ED25519", "RTT_CONSOLE",
                   "FPROTECT", "FPROTECT_ALLOW_COMBINED_REGIONS"):
        check("CONFIG_" + symbol + "=y" in conf, "Missing " + symbol)
    check("CONFIG_BOOT_SIGNATURE_TYPE_PURE=y" not in conf, "Expected hash signing")
    binary = (boot / "zephyr.bin").read_bytes()
    check(0 < len(binary) <= BOOT_LIMIT, "MCUboot must fit the protected 62 KiB partition")
    check(pq.public_key().public_bytes_raw() in binary and b"GLAZ_BOOT" in binary,
          "Wrong bootloader or public key")
    apps = list(build.glob("*/zephyr/zephyr.signed.bin"))
    check(len(apps) == 1, "Expected exactly one application zephyr.signed.bin")
    data = apps[0].read_bytes()
    signed = seal(data, ed, pq)
    # Export only CPUAPP code. Never emit UICR, key provisioning or storage.
    image = IntelHex()
    image.puts(0, binary + b"\xff" * (-len(binary) % 16))
    image.puts(BASE, signed + b"\xff" * (-len(signed) % 16))
    output = build / "glaz-hybrid.hex"
    image.write_hex_file(str(output))
    actual = IntelHex(str(output)).tobinstr(start=BASE, size=len(signed))
    check(actual == signed, "HEX round-trip mismatch")
    # Same valid Ed25519 image, with exactly one ML-DSA signature bit changed.
    image[BASE + len(signed) - 1] ^= 1
    image.write_hex_file(str(build / "negative-invalid-pq.hex"))
    print("GLAZ_PACKAGE boot_bin_B=%d prefix_B=%d sig_B=%d total_slot_B=%d" %
          ((boot / "zephyr.bin").stat().st_size, len(signed)-SIG, SIG, len(signed)))
    print("SHA256", hashlib.sha256(output.read_bytes()).hexdigest(), output)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("action", choices=["init", "pack"])
    cli.add_argument("--build", type=Path)
    args = cli.parse_args()
    root = Path(os.environ["GLAZ_PQC_HOME"])
    if args.action == "init":
        init(root)
    elif args.build:
        package(root, args.build)
    else:
        cli.error("pack requires --build")
