#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
# Test for the installer engine library (libdarling-installer).
# Usage: installer-engine.sh build DIR     make DIR/owned.pkg (needs a bsdtar with xar support: build on the host)
#        run DIR PROGRAM                   run PROGRAM (tests/src/installer_engine.c, built for the guest) in the guest
umask 022
case $1 in
build)
	set -e
	DIR=$2; w=$(mktemp -d "$DIR/work.XXXXXX"); cd "$w"
	mkdir root; echo owned > root/owned.txt; chmod 644 root/owned.txt
	bsdtar --format odc -cf - -C root . | gzip > Payload
	cat > PackageInfo <<X
<?xml version="1.0" encoding="utf-8"?>
<pkg-info format-version="2" identifier="org.darling.test.owned" version="1.0" install-location="/" auth="root">
<payload installKBytes="1" numberOfFiles="1"/>
</pkg-info>
X
	bsdtar --format xar --options xar:compression=none -cf "$DIR/owned.pkg" PackageInfo Payload
	# a package whose pbzx payload has a compressed chunk followed by a chunk that is stored as it is (a chunk that
	# did not compress has a stored length equal to its unpacked size); big.bin is 200000 bytes, byte i = (i*7+i/251)&255
	python3 - <<'PY'
import subprocess, lzma, struct, os
os.makedirs("root2", exist_ok=True)
open("root2/big.bin", "wb").write(bytes(((i * 7 + i // 251) & 255) for i in range(200000)))
cpio = subprocess.check_output(["bsdtar", "--format", "odc", "-cf", "-", "-C", "root2", "."])
split = len(cpio) // 2
first = lzma.compress(cpio[:split], format=lzma.FORMAT_XZ, check=lzma.CHECK_CRC64)
rest = cpio[split:]
with open("Payload2", "wb") as f:
    f.write(b"pbzx" + struct.pack(">Q", 0x1000000))
    f.write(struct.pack(">QQ", 0x1000000, len(first)) + first)
    f.write(struct.pack(">QQ", len(rest), len(rest)) + rest)
PY
	cp Payload2 Payload
	bsdtar --format xar --options xar:compression=none -cf "$DIR/pbzx-stored.pkg" PackageInfo Payload
	cd /; rm -rf "$w" ;;
run)
	exec "$3" "$2/owned.pkg" "$2/pbzx-stored.pkg" ;;
*) echo "usage: $0 build DIR | run DIR PROGRAM" >&2; exit 2 ;;
esac
