#!/usr/bin/env python3
"""Compare two sets of .deb files: the package names, the file lists, and the architectures (slices) of the Mach-O files.

  compare_debs.py DIR_A DIR_B

For every package in both: files only in one of them, and Mach-O files whose set of slices differs (a fat file
in one and not the other counts as its slices). Sizes of the files are not compared: two builds of the same
sources differ in the debug map and the signature. Exit status 1 when the package sets, the file lists or the slice
sets differ. Needs ar and tar (and zstd for data.tar.zst)."""
import collections
import glob
import io
import os
import re
import struct
import subprocess
import sys
import tarfile

FAT = {b"\xca\xfe\xba\xbe"}
THIN = {b"\xce\xfa\xed\xfe": "<", b"\xcf\xfa\xed\xfe": "<"}


def data_tar(deb):
    for ext in ("xz", "zst", "gz", "bz2"):
        out = subprocess.run(["ar", "p", deb, "data.tar." + ext], capture_output=True).stdout
        if out:
            if ext == "zst":
                out = subprocess.run(["zstd", "-dc"], input=out, capture_output=True, check=True).stdout
            return tarfile.open(fileobj=io.BytesIO(out))
    sys.exit("%s has no data.tar" % deb)


def slices(head):
    """The cpu types of a Mach-O file, from its first bytes; None when it is not one."""
    if head[:4] in FAT:
        n = struct.unpack(">I", head[4:8])[0]
        return tuple(sorted(struct.unpack(">I", head[8 + 20 * i:12 + 20 * i])[0] for i in range(min(n, 8))))
    if head[:4] in THIN:
        return (struct.unpack("<I", head[4:8])[0],)
    return None


def listing(deb):
    files, macho = set(), {}
    tar = data_tar(deb)
    for m in tar:
        name = m.name.lstrip("./")
        if m.isfile() or m.issym():
            files.add(name)
        if m.isfile() and m.size >= 8:
            s = slices(tar.extractfile(m).read(160))
            if s is not None:
                macho[name] = s
    return files, macho


def package(path):
    return re.sub(r"_[^_]*_([^_]*)\.deb$", r"_\1.deb", os.path.basename(path))


def main(a, b):
    left = {package(p): p for p in glob.glob(os.path.join(a, "*.deb"))}
    right = {package(p): p for p in glob.glob(os.path.join(b, "*.deb"))}
    bad = left.keys() != right.keys()
    print("packages: %d vs %d%s" % (len(left), len(right), "" if not bad else "  DIFFERENT: %s" % sorted(left.keys() ^ right.keys())))
    names = {0x7: "i386", 0x1000007: "x86_64", 0x100000c: "arm64"}
    for name in sorted(left.keys() & right.keys()):
        fa, ma = listing(left[name])
        fb, mb = listing(right[name])
        gaps = [(f, ma[f], mb.get(f)) for f in sorted(ma) if f in mb and ma[f] != mb[f]]
        print("%-52s files %6d vs %6d, only left %d, only right %d, slice differences %d" % (name, len(fa), len(fb), len(fa - fb), len(fb - fa), len(gaps)))
        for f in sorted(fa - fb)[:3]:
            print("    only left:  %s" % f)
        for f in sorted(fb - fa)[:3]:
            print("    only right: %s" % f)
        for f, x, y in gaps:
            print("    %s: %s vs %s" % (f, [names.get(c, hex(c)) for c in x], [names.get(c, hex(c)) for c in y]))
        bad |= bool(fa ^ fb or gaps)
    return 1 if bad else 0


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__.strip().splitlines()[0])
    sys.exit(main(sys.argv[1], sys.argv[2]))
