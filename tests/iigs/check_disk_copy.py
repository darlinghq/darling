# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel

"""check_disk_copy.py <command that runs the guest's bash...>

Attaches a ProDOS image that has a file and a locked file, and copies them with ditto. Nothing on the image can be changed. In the copy the
first file can be written, and the locked one stays read-only. The image and the copy are in a folder below the current one, which the guest
sees under /Volumes/SystemRoot."""

import os
import re
import shlex
import stat
import subprocess
import sys
import tempfile
from pathlib import Path

BLOCK, BLOCKS = 512, 280
UNLOCKED, LOCKED = 0xe3, 0x21 # the access byte: destroy, rename, write and read are enabled; only read, and backup is needed
TEXT = b"A text file\r"
failed = 0


def entry(kind, name, file_type, key, blocks, size, access, auxiliary, header):
	"""A directory entry of 39 bytes"""
	data = bytearray(39)
	data[0] = kind << 4 | len(name)
	data[1:1 + len(name)] = name.encode()
	data[0x10] = file_type
	data[0x11:0x18] = key.to_bytes(2, "little") + blocks.to_bytes(2, "little") + size.to_bytes(3, "little")
	data[0x1e] = access
	data[0x1f:0x21] = auxiliary.to_bytes(2, "little")
	data[0x25:0x27] = header.to_bytes(2, "little")
	return data


def image(volume, files):
	"""A volume with one directory block, its bit map in block 6, and files of one block each"""
	disk = bytearray(BLOCK * BLOCKS)
	head = bytearray(39)
	head[0] = 0xf0 | len(volume)
	head[1:1 + len(volume)] = volume.encode()
	head[0x1e:0x27] = bytes((0xc3, 39, 13)) + len(files).to_bytes(2, "little") + (6).to_bytes(2, "little") + BLOCKS.to_bytes(2, "little")
	disk[2 * BLOCK + 4:2 * BLOCK + 43] = head
	for i, (name, access) in enumerate(files):
		at = 2 * BLOCK + 4 + 39 * (i + 1)
		disk[at:at + 39] = entry(1, name, 0x04, 7 + i, 1, len(TEXT), access, 0, 2)
		disk[(7 + i) * BLOCK:(7 + i) * BLOCK + len(TEXT)] = TEXT
	for block in range(7 + len(files), BLOCKS): # a bit is set for a free block
		disk[6 * BLOCK + block // 8] |= 0x80 >> block % 8
	return disk


def check(what, right, *more):
	global failed
	failed += not right
	print(f"{'ok     ' if right else 'FAILED '} {what}", *([] if right else more))


def guest(script):
	return subprocess.run([*sys.argv[1:], "-c", "PATH=/usr/bin:/bin; " + script], stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=100)


def main():
	volume = f"COPY.{os.getpid()}"
	with tempfile.TemporaryDirectory(dir=".") as name:
		folder = Path(name).resolve()
		(folder / "disk.po").write_bytes(image(volume, [("NORMAL", UNLOCKED), ("LOCKED", LOCKED)]))
		there = shlex.quote("/Volumes/SystemRoot" + str(folder))
		result = guest(f"hdiutil attach {there}/disk.po")
		mounted = re.search(r"(/dev/disk\d+)\S*\s.*(/Volumes/\S+)", result.stdout)
		check("the image is attached", not result.returncode and mounted, result)
		if not mounted:
			return 1
		disk, mount = mounted.groups()
		try:
			result = guest(f"stat -f %Lp {mount}/NORMAL {mount}/LOCKED")
			check("its files have the permissions 644 and 444", result.stdout.split() == ["644", "444"], result)
			result = guest(f"for file in NORMAL LOCKED NEW; do echo more >> {mount}/$file && echo written; done")
			check("nothing on it can be written", "written" not in result.stdout and result.stderr.count("Read-only file system") == 3, result)
			result = guest(f"ditto --rsrc --extattr {mount} {there}/copy")
			check("ditto copies it", not result.returncode, result)
		finally:
			result = guest(f"hdiutil detach {disk}")
			check("the image is detached", not result.returncode, result)
		copy = folder / "copy"
		modes = {file: stat.S_IMODE((copy / file).stat().st_mode) for file in ("NORMAL", "LOCKED") if (copy / file).exists()}
		check("the copy has the same permissions", modes == {"NORMAL": 0o644, "LOCKED": 0o444}, modes)
		result = guest(f"echo more >> {there}/copy/NORMAL && echo new > {there}/copy/NEW")
		check("the copy can be written", not result.returncode and (copy / "NORMAL").read_bytes() == TEXT + b"more\n", result)
	print(f"{failed} failed" if failed else "all passed")
	return failed != 0


if __name__ == "__main__":
	sys.exit(main())
