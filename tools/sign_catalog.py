#!/usr/bin/env python3
"""Signs catalog.json with the Aeth release key (Ed25519).

The private key (base64 of the 32-byte seed) is read from the AETH_SIGNING_KEY
environment variable - a GitHub Actions secret. It is never printed.
Writes <file>.sig and checks it against the public key compiled into the launcher.

  AETH_SIGNING_KEY=... sign_catalog.py catalog.json aeth/aeth-public-key.txt
"""
import base64, os, sys
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey, Ed25519PublicKey
from cryptography.hazmat.primitives import serialization as s


def main():
    path, pub_path = sys.argv[1], sys.argv[2]
    seed_b64 = os.environ.get("AETH_SIGNING_KEY", "").strip()
    if not seed_b64:
        sys.exit("AETH_SIGNING_KEY is not set")
    key = Ed25519PrivateKey.from_private_bytes(base64.b64decode(seed_b64))
    data = open(path, "rb").read()
    sig = key.sign(data)

    expected = open(pub_path, encoding="utf-8").read().strip()
    actual = base64.b64encode(key.public_key().public_bytes(s.Encoding.Raw, s.PublicFormat.Raw)).decode()
    if actual != expected:
        sys.exit("AETH_SIGNING_KEY does not match aeth/aeth-public-key.txt - launchers would reject this catalog")
    Ed25519PublicKey.from_public_bytes(base64.b64decode(expected)).verify(sig, data)

    with open(path + ".sig", "w", newline="\n") as f:
        f.write(base64.b64encode(sig).decode() + "\n")
    print(f"signed {path}")


if __name__ == "__main__":
    main()
