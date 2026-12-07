#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Import coverage of PEF applications against Darling's Carbon (plan pef-tier2-carbon, section 3).

Readers: what an image exports (nm text), which images it depends on (otool -L style text) and the
reach set of an image (itself and its transitive dependencies, because dlsym on a handle searches those
too).

Inputs are text only: nm output and dependency lists of Darling's own build outputs, the header text of
this repository, and the TSV that src/libpef/tools/pefimports prints. This script never opens a Mach-O
or a PEF file.
"""
import os
import re
import sys

# ---------------------------------------------------------------------------------------------- nm


def parse_nm(text):
    """nm -g text -> {C name: code, data or alias (an indirect re-export)}, defined globals, no leading underscore."""
    if "(for architecture" in text:
        raise ValueError("nm text of a fat file: run nm with one -arch")
    syms = {}
    for line in text.splitlines():
        parts = line.split()
        if len(parts) == 3 and re.fullmatch(r"[0-9a-fA-F]+", parts[0]):
            kind, name = parts[1], parts[2]
        elif len(parts) == 2:
            kind, name = parts
        elif len(parts) >= 4 and parts[0] == "I" and parts[2] == "(indirect":
            kind, name = parts[0], parts[1]  # a re-exported alias: "I _memcpy (indirect for __platform_memmove)"
        else:
            continue
        if len(kind) != 1 or not kind.isalpha() or kind in "Uu":
            continue
        if name.startswith("_"):
            name = name[1:]
        if name:
            syms[name] = "code" if kind in "Tt" else "alias" if kind == "I" else "data"
    return syms


def parse_deps(text):
    """otool -L / llvm-objdump --dylibs-used text -> the install names listed, in order."""
    return re.findall(r"^\s+(\S+) \(", text, flags=re.M)


def image_id(install_name):
    return os.path.basename(install_name)


class Image:
    def __init__(self, ident, exports, deps, arch, ppc_slice):
        self.ident = ident
        self.exports = exports
        self.deps = [image_id(d) for d in deps]
        self.arch = arch
        self.ppc_slice = bool(ppc_slice)  # the framework's CMake calls darling_ppc_library()

    @property
    def basis(self):
        return "ppc" if self.arch == "ppc" else "i386-proxy" if self.ppc_slice else "i386"


def load_images(manifest_path):
    """Manifest TSV, one image per line: id, nm file, deps file, arch (ppc|i386), ppc slice (0|1).
    Relative file names are taken from the manifest's directory. A deps file starts with the install name of
    its own image, as otool -L prints it. Fails on a malformed or duplicate line."""
    base = os.path.dirname(os.path.abspath(manifest_path))
    images = {}
    with open(manifest_path) as fh:
        for n, line in enumerate(fh, 1):
            if not line.strip() or line.startswith("#"):
                continue
            f = line.rstrip("\n").split("\t")
            if len(f) != 5 or f[3] not in ("ppc", "i386") or f[4] not in ("0", "1"):
                raise ValueError("%s:%d: want id, nm file, deps file, arch (ppc|i386), ppc slice (0|1)" % (manifest_path, n))
            if f[0] in images:
                raise ValueError("%s:%d: image %s listed twice" % (manifest_path, n, f[0]))
            with open(os.path.join(base, f[2])) as b:
                deps = parse_deps(b.read())
            if not deps or image_id(deps[0]) != f[0]:
                raise ValueError("%s:%d: the first line of %s is not the id of %s" % (manifest_path, n, f[2], f[0]))
            with open(os.path.join(base, f[1])) as a:
                images[f[0]] = Image(f[0], parse_nm(a.read()), deps, f[3], f[4] == "1")
    return images


def reach_set(images, ident):
    """The image and every image it depends on, transitively. Dependencies without an entry in
    images are not followed (their exports are unknown)."""
    seen, stack = set(), [ident]
    while stack:
        cur = stack.pop()
        if cur in seen or cur not in images:
            continue
        seen.add(cur)
        stack.extend(images[cur].deps)
    return seen


def missing_deps(images, idents):
    """Images that the reach sets of idents depend on and the manifest has no entry for."""
    out = set()
    for ident in idents:
        for i in reach_set(images, ident):
            out.update(d for d in images[i].deps if d not in images)
    return sorted(out)
