## @file
# @brief Generate stable, separate Ed25519 development signing identities outside Git.
# @author Javier Longares Abaiz
# @par Contact
# j.longares@abluethinginthecloud.com
# @par Website
# https://abluethinginthecloud.com/
# Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
# SPDX-License-Identifier: LicenseRef-ABTC-Proprietary

"""Generate stable, separate DEV Ed25519 signing identities outside Git."""
from pathlib import Path
import os
import hashlib

from cryptography.hazmat.primitives import serialization
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey


## @brief Generate or reuse both private keys and derive public verification material.
# @return None. Prints public-key fingerprints and key directory.
# @exception SystemExit if an existing key is not Ed25519; filesystem or cryptography exceptions propagate.
def main():
    key_dir = Path.home() / ".abtc" / "glaz" / "secure-boot-dev"
    key_dir.mkdir(parents=True, mode=0o700, exist_ok=True)
    if os.name == "posix":
        key_dir.chmod(0o700)
    for name in ("nsib-ed25519", "application-ed25519"):
        path = key_dir / (name + ".pem")
        if not path.exists():
            key = Ed25519PrivateKey.generate()
            data = key.private_bytes(
                serialization.Encoding.PEM,
                serialization.PrivateFormat.PKCS8,
                serialization.NoEncryption(),
            )
            # Exclusive create: do not replace an existing trust root.
            with os.fdopen(os.open(path, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600), "wb") as stream:
                stream.write(data)
        key = serialization.load_pem_private_key(path.read_bytes(), password=None)
        if not isinstance(key, Ed25519PrivateKey):
            raise SystemExit(f"Expected an Ed25519 private key: {path}")
        if os.name == "posix":
            path.chmod(0o600)
        public = key.public_key().public_bytes(
            serialization.Encoding.PEM,
            serialization.PublicFormat.SubjectPublicKeyInfo,
        )
        (key_dir / (name + ".pub.pem")).write_bytes(public)
        print(f"{name}: public key SHA-256 {hashlib.sha256(public).hexdigest()}")
    print(f"Development keys: {key_dir}")
    print("Keep a private backup. No device was accessed or programmed.")


if __name__ == "__main__":
    main()
