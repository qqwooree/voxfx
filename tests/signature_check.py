#!/usr/bin/env python3
"""Checks the launcher's Ed25519 code (aeth/third_party/monocypher) against another implementation.

  signature_check.py <compiled signature_check.c>

Every signature made with a random key has to pass, and has to fail once a bit of it or of the message is flipped.
"""
import os, random, struct, subprocess, sys
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
from cryptography.hazmat.primitives import serialization as s

N = 4000
data, expected = bytearray(), []
for i in range(N):
    k = Ed25519PrivateKey.generate()
    pub = k.public_key().public_bytes(s.Encoding.Raw, s.PublicFormat.Raw)
    msg = os.urandom(random.choice([1, 63, 64, 111, 112, 128, 5088, 9000]))
    sig = k.sign(msg)
    bad_msg, bad_sig = bytearray(msg), bytearray(sig)
    bad_msg[random.randrange(len(msg))] ^= 1 << random.randrange(8)
    bad_sig[random.randrange(64)] ^= 1 << random.randrange(8)
    for m, g, ok in ((msg, sig, "1"), (bad_msg, sig, "0"), (msg, bad_sig, "0")):
        data += pub + g + struct.pack("<I", len(m)) + m
        expected.append(ok)
out = subprocess.run([sys.argv[1]], input=bytes(data), stdout=subprocess.PIPE, check=True).stdout.decode().strip()
wrong = sum(a != b for a, b in zip(out, expected))
print(f"{N} keys, {len(expected)} checks, {wrong} wrong answers")
sys.exit(wrong != 0 or len(out) != len(expected))
