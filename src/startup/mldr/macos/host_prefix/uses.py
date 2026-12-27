#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""uses.py COCOTRON_DIR OUT_DIR: lists, per package, every identifier cocotron's sources use from that package.

The output is one file per package (OUT_DIR/<pkg>.txt), sorted, "name<TAB>count<TAB>first file:line", so that
a cocotron update shows as a diff of uses/*.txt. Whether a name is a function, a type or a macro is decided
later by gen_stubs.py against the real header; this script only reads cocotron.
Tests, examples and the Wayland test programs are not part of a framework build and are skipped.
"""
import os, re, sys

LIBS = ("AppKit", "CoreGraphics", "CoreText", "Onyx2D")
SKIP_DIRS = {"tests", "examples", ".git"}
EXTS = (".m", ".mm", ".c", ".h")
PKG = {
    "freetype": r"FT_\w+|FTC_\w+|TT_\w+|T1_\w+|FREETYPE_\w+|BDF_\w+|PS_\w+|CFF_\w+",
    "fontconfig": r"Fc[A-Z]\w*|FC_\w+",
    "png": r"png_\w+|PNG_\w+|Png\w+(?=\s*\()",
    "jpeg": r"jpeg_\w+|j_\w+_ptr|JSAMP\w*|JCS_\w+|JDIMENSION|JPEG_\w+|J(?:MSG|ERR)_\w+|JOCTET|DCTSIZE\w*|JERR\w*",
    "tiff": r"TIFF\w*|_TIFF\w+|tsize_t|toff_t|thandle_t|tdata_t|tstrip_t|ttile_t|tsample_t|tdir_t",
    "gif": r"[DE]Gif\w+|Gif[A-Z]\w+|GIF_\w+|SavedImage|ColorMapObject|ExtensionBlock|GraphicsControlBlock|[A-Z_]+_EXT_FUNC_CODE",
    "dbus": r"dbus_\w+|DBus\w+|DBUS_\w+",
    "zlib": r"inflate\w*|deflate\w*|z_stream|z_streamp|Z_\w+|MAX_WBITS|zlib\w+|crc32|adler32|compressBound|gz\w+(?=\s*\()",
}
# names that match a pattern but belong to cocotron or Apple code
NOT_PKG = re.compile(r"^(PS_\w*|CFF_\w*|BDF_\w*|T1_\w*|FC_SCALABLE_DUMMY)$")
RX = {k: re.compile(r"(?<![A-Za-z0-9_])(" + v + r")(?![A-Za-z0-9_])") for k, v in PKG.items()}
STRING = re.compile(r'"(?:\\.|[^"\\\n])*"')
COMMENT = re.compile(r"/\*.*?\*/|//[^\n]*", re.S)

def strip(text):
    # keep line numbers: replace each comment by its newlines only
    return COMMENT.sub(lambda m: "\n" * m.group(0).count("\n"), text)

def main(root, out):
    seen = {k: {} for k in PKG}
    for lib in LIBS:
        base = os.path.join(root, lib)
        for d, dirs, files in os.walk(base):
            dirs[:] = sorted(x for x in dirs if x not in SKIP_DIRS)
            for f in sorted(files):
                if not f.endswith(EXTS):
                    continue
                path = os.path.join(d, f)
                rel = os.path.relpath(path, root)
                with open(path, encoding="utf-8", errors="replace") as fh:
                    text = strip(fh.read())
                for n, line in enumerate(text.split("\n"), 1):
                    line = STRING.sub('""', line)
                    if "#" in line[:3] and re.match(r"\s*#\s*(include|import)", line):
                        continue
                    for pkg, rx in RX.items():
                        for m in rx.finditer(line):
                            name = m.group(1)
                            if pkg in ("freetype",) and NOT_PKG.match(name):
                                continue
                            ent = seen[pkg].setdefault(name, [0, "%s:%d" % (rel, n)])
                            ent[0] += 1
    os.makedirs(out, exist_ok=True)
    for pkg, names in seen.items():
        with open(os.path.join(out, pkg + ".txt"), "w") as fh:
            for name in sorted(names):
                c, where = names[name]
                fh.write("%s\t%d\t%s\n" % (name, c, where))

if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("usage: uses.py COCOTRON_DIR OUT_DIR")
    main(sys.argv[1], sys.argv[2])
