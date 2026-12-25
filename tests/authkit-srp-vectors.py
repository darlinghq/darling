#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
#
# Writes authkit-srp-vectors.h, the test vectors of authkit-srp.m, to standard output. They come from other implementations
# than the one that is tested: SRP from pysrp (https://github.com/cocagne/pysrp, MIT licence), AES from the Python package
# cryptography (Apache 2.0 or BSD licence), the rest from Python's own library. Both packages are only needed to run this script:
#   pip install srp cryptography
# The secrets are derived from fixed texts, so the output is always the same.
import hashlib
import hmac
import plistlib

import srp._pysrp as srp
from cryptography.hazmat.primitives import padding
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
from cryptography.hazmat.primitives.ciphers.aead import AESGCM

srp.rfc5054_enable()
srp.no_username_in_x()


def exchange(user, password, salt, number):
    a = hashlib.sha256(b"a%d" % number).digest()
    b = hashlib.sha256(b"b%d" % number).digest()
    N, g = srp.get_ng(srp.NG_2048, None, None)
    v = srp.long_to_bytes(pow(g, srp.gen_x(hashlib.sha256, salt, user, password), N))
    client = srp.User(user, password, hash_alg=srp.SHA256, bytes_a=a.rjust(256, b"\0"))
    _, A = client.start_authentication()
    server = srp.Verifier(user, salt, v, A, hash_alg=srp.SHA256, bytes_b=b.rjust(256, b"\0"))
    _, B = server.get_challenge()
    M1 = client.process_challenge(salt, B)
    M2 = server.verify_session(M1)
    client.verify_session(M2)
    assert client.authenticated() and server.authenticated()
    return dict(user=user, P=password, salt=salt, a=a, A=A, B=B, M1=M1, M2=M2, K=client.get_session_key()), \
        srp.long_to_bytes(server.S)


def text(value):
    return '"%s"' % (value.hex() if isinstance(value, bytes) else value)


print("// Written by authkit-srp-vectors.py. Do not edit.\n")
print("// RFC 5054, appendix A")
print('static const char kPrime2048[] = "%X";\n' % srp.get_ng(srp.NG_2048, None, None)[0])
print("static const struct { const char *name, *user, *P, *salt, *a, *A, *B, *M1, *M2, *K; } kExchanges[] = {")
P = hashlib.sha256(b"stretched password").digest()
wanted = [
    ("ordinary", "user@example.com", b"0123456789abcdef", lambda v, S: len(v["A"]) == len(v["B"]) == len(S) == 256),
    ("A starts with a zero byte", "user@example.com", b"0123456789abcdef", lambda v, S: len(v["A"]) < 256),
    ("B starts with a zero byte", "user@example.com", b"0123456789abcdef", lambda v, S: len(v["B"]) < 256),
    ("S starts with a zero byte", "user@example.com", b"0123456789abcdef", lambda v, S: len(S) < 256),
    ("the salt starts with a zero byte", "user@example.com", b"\0\0" + b"salt" * 4, lambda v, S: True),
    ("a user name that is not ASCII", "u\u017eivatel@example.com", b"0123456789abcdef", lambda v, S: True),
]
number = 0
for name, user, salt, condition in wanted:
    while True:
        number += 1
        values, S = exchange(user, P, salt, number)
        if condition(values, S):
            break
    print('\t{ "%s", "%s",' % (name, user))
    print(",\n".join("\t\t" + text(values[key]) for key in ("P", "salt", "a", "A", "B", "M1", "M2", "K")) + " },")
print("};\n")

password = "p\u00e4ssword".encode()
salt = bytes(range(16))
digest = hashlib.sha256(password).digest()
print("static const char kPasswordHex[] = %s;" % text(password))
print("static const char kStretchSalt[] = %s;" % text(salt))
print("enum { kStretchIterations = 20000 };")
print("static const char kStretchedS2K[] = %s;" % text(hashlib.pbkdf2_hmac("sha256", digest, salt, 20000, 32)))
print("static const char kStretchedS2KFO[] = %s;\n" % text(hashlib.pbkdf2_hmac("sha256", digest.hex().encode(), salt, 20000, 32)))

K = hashlib.sha256(b"K").digest()
plain = plistlib.dumps({"key": "value"})
padder = padding.PKCS7(128).padder()
encryptor = Cipher(algorithms.AES(hmac.digest(K, b"extra data key:", "sha256")),
                   modes.CBC(hmac.digest(K, b"extra data iv:", "sha256")[:16])).encryptor()
print("static const char kSessionKey[] = %s;" % text(K))
print("static const char kPlain[] = %s;" % text(plain))
print("static const char kSessionData[] = %s;" % text(encryptor.update(padder.update(plain) + padder.finalize()) + encryptor.finalize()))
vector = hashlib.sha256(b"vector").digest()[:16]
print("static const char kApplicationToken[] = %s;" % text(b"XYZ" + vector + AESGCM(K).encrypt(vector, plain, b"XYZ")))
