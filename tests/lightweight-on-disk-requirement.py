#!/usr/bin/env python3
"""Makes the files that lightweight-on-disk-requirement.swift checks.

usage: lightweight-on-disk-requirement.py <thin signed 64-bit Mach-O file> <output directory>

The input only provides code to sign; adhoc-sign makes a suitable one. Needs openssl. The signature layout is the one of the
public <kern/cs_blobs.h>. The certificates carry Apple's names and extensions, but their root is made here.
"""
import base64, hashlib, os, struct, subprocess, sys, tempfile

source, output = open(sys.argv[1], "rb").read(), sys.argv[2]
work = tempfile.TemporaryDirectory()
assert struct.unpack_from("<I", source)[0] == 0xfeedfacf, "not a thin 64-bit Mach-O file"


def blob(magic, payload):
    return struct.pack(">II", magic, len(payload) + 8) + payload


def sign(identifier, team=None, certified=False, signed=True, cpu=None, resources=None, info=None):
    data = bytearray(source)
    if cpu:
        struct.pack_into("<II", data, 4, *cpu)
    count, size = struct.unpack_from("<II", data, 16)
    offset = 32
    for _ in range(count):
        command, length = struct.unpack_from("<II", data, offset)
        name = bytes(data[offset + 8:offset + 24]).rstrip(b"\0")
        if command == 0x1d:
            signature = offset
        elif command == 0x19 and name == b"__LINKEDIT":
            linkedit = offset
        elif command == 0x19 and name == b"__TEXT":
            text = struct.unpack_from("<Q", data, offset + 48)[0]
        offset += length
    limit = struct.unpack_from("<I", data, signature + 8)[0]
    del data[limit:]
    reserved = 0x4000 if signed else 0
    used = limit + reserved - struct.unpack_from("<Q", data, linkedit + 40)[0]
    struct.pack_into("<Q", data, linkedit + 32, (used + 0x3fff) & ~0x3fff)
    struct.pack_into("<Q", data, linkedit + 48, used)
    if not signed:
        assert signature + 16 == offset, "the signature is not the last load command"
        data[signature:offset] = bytes(16)
        struct.pack_into("<II", data, 16, count - 1, size - 16)
        return bytes(data)
    struct.pack_into("<I", data, signature + 12, reserved)

    requirements = blob(0xfade0c01, bytes(4))
    strings = identifier.encode() + b"\0"
    team_offset = 88 + len(strings) if team else 0
    strings += team.encode() + b"\0" if team else b""
    special = [hashlib.sha256(part).digest() if part else bytes(32) for part in (resources, requirements, info)]
    pages = [hashlib.sha256(data[page:page + 4096]).digest() for page in range(0, limit, 4096)]
    directory = blob(0xfade0c02, struct.pack(">IIIIIIIBBBBIIIIQQQQ", 0x20400, 0 if certified else 2,
        88 + len(strings) + 32 * len(special), 88, len(special), len(pages), limit, 32, 2, 0, 12, 0, 0, team_offset, 0, 0, 0,
        text, 1) + strings + b"".join(special + pages))
    cms = b""
    if certified:
        path = os.path.join(work.name, "directory")
        open(path, "wb").write(directory)
        cms = subprocess.run(["openssl", "cms", "-sign", "-binary", "-outform", "DER", "-md", "sha256", "-in", path, "-signer",
            certificate("leaf"), "-inkey", certificate("leaf", "key"), "-certfile", certificate("chain")],
            check=True, stdout=subprocess.PIPE).stdout
    index, body = b"", b""
    for slot, part in ((0, directory), (2, requirements), (0x10000, blob(0xfade0b01, cms))):
        index += struct.pack(">II", slot, 36 + len(body))
        body += part
    superblob = blob(0xfade0cc0, struct.pack(">I", 3) + index + body)
    assert len(superblob) <= reserved
    return bytes(data) + superblob.ljust(reserved, b"\0")


def certificate(name, kind="pem"):
    return os.path.join(work.name, name + "." + kind)


def make_certificates():
    config = certificate("openssl", "cnf")
    open(config, "w").write("""[req]
distinguished_name=dn
[dn]
[ca]
basicConstraints=critical,CA:TRUE
keyUsage=critical,keyCertSign
1.2.840.113635.100.6.2.6=ASN1:NULL
1.2.840.113635.100.6.2.1=ASN1:NULL
[leaf]
basicConstraints=critical,CA:FALSE
keyUsage=critical,digitalSignature
extendedKeyUsage=critical,codeSigning
1.2.840.113635.100.6.1.9=ASN1:NULL
1.2.840.113635.100.6.1.12=ASN1:NULL
1.2.840.113635.100.6.1.13=ASN1:NULL
""")
    subjects = (("root", "/C=US/O=Apple Inc./OU=Apple Certification Authority/CN=Apple Root CA", None),
        ("authority", "/C=US/O=Apple Inc./OU=Apple Certification Authority/CN=Developer ID Certification Authority", "root"),
        ("leaf", "/UID=ABCDEFG123/CN=Developer ID Application: Example (ABCDEFG123)/OU=ABCDEFG123/O=Example/C=US", "authority"))
    for name, subject, issuer in subjects:
        subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "3650", "-config", config,
            "-extensions", "leaf" if name == "leaf" else "ca", "-subj", subject, "-keyout", certificate(name, "key"),
            "-out", certificate(name)] + (["-CA", certificate(issuer), "-CAkey", certificate(issuer, "key")] if issuer else []),
            check=True, stderr=subprocess.DEVNULL)
    open(certificate("chain"), "w").write(open(certificate("authority")).read() + open(certificate("root")).read())


def write(name, data):
    path = os.path.join(output, name)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, "wb").write(data)


def universal(*slices):
    header, body, position = struct.pack(">II", 0xcafebabe, len(slices)), b"", 0x4000
    for cpu, data in slices:
        header += struct.pack(">IIIII", *cpu, position + len(body), len(data), 14)
        body += data.ljust((len(data) + 0x3fff) & ~0x3fff, b"\0")
    return header.ljust(position, b"\0") + body


def flip(data, offset):
    return data[:offset] + bytes([data[offset] ^ 1]) + data[offset + 1:]


make_certificates()
adhoc = sign("org.example.tool")
write("adhoc", adhoc)
write("unsigned", sign("", signed=False))
write("altered-code", flip(adhoc, 0x1000 - 1))
write("altered-directory", flip(adhoc, adhoc.rindex(b"org.example.tool")))
write("claimed-team", sign("org.example.tool", team="ABCDEFG123"))
forged = sign("org.example.tool", team="ABCDEFG123", certified=True)
write("forged", forged)
write("altered-forged", flip(forged, forged.rindex(b"ABCDEFG123\0") + 1))
write("quote", sign('a" or anchor apple or identifier "b'))
write("backslash", sign("a\\b"))
write("unicode", sign("org.example.\u00e9"))
intel, arm = (0x01000007, 3), (0x0100000c, 0)
write("universal", universal((intel, sign("org.example.tool", cpu=intel)), (arm, sign("org.example.tool", cpu=arm))))
write("universal-mixed", universal((intel, sign("org.example.intel", cpu=intel)), (arm, sign("org.example.arm", cpu=arm))))

info = b"""<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict><key>CFBundleExecutable</key><string>tool</string><key>CFBundleIdentifier</key>
<string>org.example.bundle</string><key>CFBundlePackageType</key><string>APPL</string></dict></plist>
"""
seal = base64.b64encode(hashlib.sha256(b"sealed").digest()).decode()
resources = ("""<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict><key>files</key><dict/><key>files2</key><dict><key>Resources/text</key><dict><key>hash2</key><data>%s</data></dict></dict><key>rules</key><dict><key>^Resources/</key>
<true/></dict><key>rules2</key><dict><key>^.*</key><true/><key>^Info\\.plist$</key><dict><key>omit</key><true/><key>weight</key><real>20</real></dict>
</dict></dict></plist>
""" % seal).encode()
tool = sign("org.example.bundle", resources=resources, info=info)
for name, text in (("Sealed.app", b"sealed"), ("Altered.app", b"altered")):
    write(name + "/Contents/Info.plist", info)
    write(name + "/Contents/MacOS/tool", tool)
    write(name + "/Contents/_CodeSignature/CodeResources", resources)
    write(name + "/Contents/Resources/text", text)
