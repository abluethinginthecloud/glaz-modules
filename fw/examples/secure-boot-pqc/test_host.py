# Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
# SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
"""Build the actual gate verifier on the host. No board, SDK or real keys needed."""
import ctypes
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

from cryptography.exceptions import InvalidSignature
from intelhex import IntelHex
import lab


class Hybrid(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.work = root = Path(tmp.name)
        src = Path(__file__).resolve().parent
        ml = Path(os.environ["GLAZ_PQC_HOME"]) / "mldsa-native" / "mldsa"
        lib = root / "verify.so"
        subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-O2", "-shared",
                        "-fPIC", "-I", str(ml), "-DMLD_CONFIG_PARAMETER_SET=65",
                        "-DMLD_CONFIG_NO_SIGN_API", "-DMLD_CONFIG_NO_KEYPAIR_API",
                        "-DMLD_CONFIG_NO_RANDOMIZED_API", str(ml / "mldsa_native.c"),
                        str(src / "gate" / "verify.c"), "-o", str(lib)], check=True)
        cls.verify = ctypes.CDLL(str(lib)).glaz_verify
        cls.verify.argtypes = [ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p]
        cls.verify.restype = ctypes.c_int
        lab.init(root)
        cls.ed, cls.pq = lab.keys(root)
        cls.pk = cls.pq.public_key().public_bytes_raw()
        payload = root / "app.bin"
        payload.write_bytes(bytes(range(256)) * 32)
        cls.images = []
        for flags in ([], ["--security-counter", "9"]):
            out = root / "ed.bin"
            subprocess.run(["imgtool", "sign", "--key", str(root / "ed25519.pem"),
                            "--version", "1.0.0", "--align", "4", "--header-size", "512",
                            "--pad-header", "--slot-size", str(lab.SLOT), *flags,
                            str(payload), str(out)], check=True)
            cls.images.append(out.read_bytes())

    def test_interoperability(self):
        for data in self.images:
            signed = lab.seal(data, self.ed, self.pq)
            self.assertEqual(self.verify(signed, len(signed), self.pk), 0)
            self.assertEqual(self.verify(signed.ljust(lab.SLOT, b"\xff"), lab.SLOT, self.pk), 0)

    def test_reject(self):
        for data in self.images:
            signed = lab.seal(data, self.ed, self.pq)
            for size in (0, 31, 32, len(data), len(signed)-1):
                self.assertNotEqual(self.verify(signed[:size], size, self.pk), 0)
            wrong = lab.mldsa.MLDSA65PrivateKey.generate().public_key().public_bytes_raw()
            self.assertNotEqual(self.verify(signed, len(signed), wrong), 0)
            for pos in (0, 8, 10, 15, 16, 512, len(data)-1, len(data), len(signed)-1):
                bad = bytearray(signed)
                bad[pos] ^= 0x80
                self.assertNotEqual(self.verify(bytes(bad), len(bad), self.pk), 0, pos)
            with self.assertRaises((InvalidSignature, ValueError)):
                lab.seal(data[:-1] + bytes([data[-1] ^ 1]), self.ed, self.pq)
            with self.assertRaises(ValueError):
                lab.seal(data + b"unexpected", self.ed, self.pq)

    def test_package_roundtrip(self):
        # Fixture stands in for Zephyr build artifacts; never flash this test.
        build = self.work / "build"
        boot = build / "mcuboot" / "zephyr"
        boot.mkdir(parents=True)
        (boot / ".config").write_text(
            "CONFIG_BOOT_GO_HOOKS=y\nCONFIG_BOOT_VALIDATE_SLOT0=y\n"
            "CONFIG_SINGLE_APPLICATION_SLOT=y\nCONFIG_BOOT_SIGNATURE_TYPE_ED25519=y\n"
            "CONFIG_RTT_CONSOLE=y\nCONFIG_FPROTECT=y\n"
            "CONFIG_FPROTECT_ALLOW_COMBINED_REGIONS=y\n", encoding="utf-8")
        marker = self.pk + b"GLAZ_BOOT"
        app = build / "glaz" / "zephyr"
        app.mkdir(parents=True)
        (app / "zephyr.signed.bin").write_bytes(self.images[0])
        (boot / "zephyr.bin").write_bytes(marker.ljust(lab.BOOT_LIMIT + 1, b"\xff"))
        with self.assertRaisesRegex(ValueError, "protected 62 KiB"):
            lab.package(self.work, build)
        (boot / "zephyr.bin").write_bytes(marker)
        lab.package(self.work, build)
        image = IntelHex(str(build / "glaz-hybrid.hex"))
        self.assertLess(image.maxaddr(), lab.BASE + lab.SLOT)
        slot = image.tobinstr(start=lab.BASE, size=lab.SLOT)
        self.assertEqual(self.verify(slot, len(slot), self.pk), 0)
        negative = IntelHex(str(build / "negative-invalid-pq.hex"))
        self.assertEqual(image.addresses(), negative.addresses())
        changed = [i for i in image.addresses() if image[i] != negative[i]]
        self.assertEqual(changed, [lab.BASE + len(self.images[0]) + lab.SIG - 1])
        self.assertEqual(image[changed[0]] ^ negative[changed[0]], 1)
        bad = negative.tobinstr(start=lab.BASE, size=lab.SLOT)
        self.assertEqual(lab.prefix_length(bad, self.ed), len(self.images[0]))
        self.assertNotEqual(self.verify(bad, len(bad), self.pk), 0)


if __name__ == "__main__":
    unittest.main()
