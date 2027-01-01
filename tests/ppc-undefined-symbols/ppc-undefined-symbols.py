#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
#
# Checks the thin ppc slices of a build (the files of ppc-slices.manifest) the way a dlopen(RTLD_NOW) of each
# would: every image the slice loads has to exist as a ppc image, and every undefined symbol of the slice has to be
# defined by an image it loads (directly, or through the libraries that image re-exports).
#
#   ppc-undefined-symbols.py --manifest <build>/ppc-slices.manifest --toolchain-bin <toolchain>/bin
#                            [--triple powerpc-apple-darwin8] [--extra <thin ppc image>...] [--allow <file>]
#                            [--only <install name or file name>...] [--without <install name>...]
#
# --extra names images that are installed but not in the manifest (the private libgcc_s the slices load); each is
# known by the install name of its LC_ID_DYLIB. --without leaves images of the manifest out, as if they had no ppc build
# (what they define is then missing, which tests the check itself).
#
# Every process has libSystem loaded before any other image, and a symbol that an image leaves to be looked up at
# run time (-undefined dynamic_lookup) is searched in all loaded images, so what libSystem and the libraries it
# re-exports define counts as defined for every image. The libraries that have no ppc build, and the symbols they would define, are what it finds: a slice linked with
# -undefined dynamic_lookup (ALLOW_UNDEFINED in cmake/darling_ppc.cmake) links although it names symbols nothing
# provides, and fails only when the image is loaded with RTLD_NOW. The report is grouped by library.
#
# The allow file lists known gaps, one per line, "<install name of the slice or its file name> <symbol>" for a
# symbol and "<install name of the slice or its file name> image <install name of the missing image>" for a
# dependency without a ppc build; '#' starts a comment. Exit status: 0 when nothing but allowed gaps is found,
# 1 when something else is missing (and allowed entries that are no longer needed are reported), 2 on a usage error.

import argparse
import os
import re
import subprocess
import sys


def run(argv):
    result = subprocess.run(argv, stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True)
    if result.returncode != 0:
        raise RuntimeError("%s failed: %s" % (" ".join(argv), result.stderr.strip()))
    return result.stdout


class Image:
    def __init__(self, path, install_name):
        self.path = path
        self.install_name = install_name
        self.label = install_name or os.path.basename(path)
        self.deps = []        # (install name, kind), kind: load, weak, reexport, upward, lazy
        self.own_exports = None
        self.undefined = None  # (symbol, weak)
        self.id_name = None


LOAD_KINDS = {
    "LC_LOAD_DYLIB": "load",
    "LC_LOAD_WEAK_DYLIB": "weak",
    "LC_REEXPORT_DYLIB": "reexport",
    "LC_LOAD_UPWARD_DYLIB": "upward",
    "LC_LAZY_LOAD_DYLIB": "lazy",
}


def read_dependencies(otool, image):
    cmd = None
    for line in run([otool, "-l", image.path]).splitlines():
        fields = line.split()
        if len(fields) >= 2 and fields[0] == "cmd":
            cmd = fields[1]
        elif cmd in LOAD_KINDS and len(fields) >= 2 and fields[0] == "name":
            image.deps.append((fields[1], LOAD_KINDS[cmd]))
            cmd = None
        elif cmd == "LC_ID_DYLIB" and len(fields) >= 2 and fields[0] == "name":
            image.id_name = fields[1]
            cmd = None


SYMBOL = re.compile(r"(?<![-\w])external\s+(\S+)")


def read_symbols(nm, image):
    exports = set()
    undefined = []
    for line in run([nm, "-m", image.path]).splitlines():
        m = SYMBOL.search(line)
        if not m:
            continue
        name = m.group(1)
        if "(undefined" in line:
            weak = "weak" in line.split("external")[0] or "weak" in line.split("(undefined")[1].split(")")[0]
            undefined.append((name, weak))
        elif not line.lstrip().startswith("(prebound"):
            exports.add(name)
    image.own_exports = exports
    image.undefined = undefined


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--manifest", required=True, help="ppc-slices.manifest of the build")
    ap.add_argument("--toolchain-bin", required=True, help="directory of the ppc toolchain's nm and otool")
    ap.add_argument("--triple", default="powerpc-apple-darwin8")
    ap.add_argument("--extra", nargs="*", default=[], help="thin ppc images that are not in the manifest")
    ap.add_argument("--libsystem", default="/usr/lib/libSystem.B.dylib",
                    help="the install name of the image every process has loaded (default %(default)s)")
    ap.add_argument("--allow", help="file of known gaps")
    ap.add_argument("--only", nargs="*", default=[], help="check these slices only (install name or file name)")
    ap.add_argument("--without", nargs="*", default=[], help="leave these images out (install names)")
    args = ap.parse_args()

    nm = os.path.join(args.toolchain_bin, args.triple + "-nm")
    otool = os.path.join(args.toolchain_bin, args.triple + "-otool")
    for tool in (nm, otool):
        if not os.access(tool, os.X_OK):
            print("ppc-undefined-symbols: %s is not executable" % tool, file=sys.stderr)
            return 2

    images = []
    by_install_name = {}
    with open(args.manifest) as f:
        for line in f:
            line = line.rstrip("\n")
            if not line:
                continue
            parts = line.split("|")
            if len(parts) != 3:
                print("ppc-undefined-symbols: malformed manifest line: %s" % line, file=sys.stderr)
                return 2
            _, path, install_name = parts
            if install_name in args.without:
                continue
            if not os.path.isfile(path):
                print("ppc-undefined-symbols: missing slice %s" % path, file=sys.stderr)
                return 2
            image = Image(path, install_name)
            images.append(image)
            if install_name:
                by_install_name[install_name] = image
    for path in args.extra:
        if not os.path.isfile(path):
            print("ppc-undefined-symbols: missing image %s" % path, file=sys.stderr)
            return 2
        extra = Image(path, "")
        read_dependencies(otool, extra)
        if not extra.id_name:
            print("ppc-undefined-symbols: %s has no install name" % path, file=sys.stderr)
            return 2
        extra.install_name = extra.id_name
        extra.label = extra.id_name
        images.append(extra)
        by_install_name[extra.id_name] = extra
    for image in images:
        if not image.deps and image.id_name is None:
            read_dependencies(otool, image)
        read_symbols(nm, image)

    # what a load of the image makes visible: its own exports and those of the images it re-exports, transitively
    visible_cache = {}

    def visible(image, seen=None):
        if image.label in visible_cache:
            return visible_cache[image.label]
        seen = seen or set()
        if image.label in seen:
            return set()
        seen.add(image.label)
        result = set(image.own_exports)
        for name, kind in image.deps:
            if kind == "reexport" and name in by_install_name:
                result |= visible(by_install_name[name], seen)
        visible_cache[image.label] = result
        return result

    allowed = set()
    if args.allow:
        with open(args.allow) as f:
            for line in f:
                line = line.split("#", 1)[0].strip()
                if line:
                    allowed.add(tuple(line.split()))
    used_allowed = set()

    selected = images
    if args.only:
        selected = [i for i in images if i.install_name in args.only or os.path.basename(i.path) in args.only
                    or i.label in args.only]
        if not selected:
            print("ppc-undefined-symbols: no slice matches %s" % " ".join(args.only), file=sys.stderr)
            return 2

    failures = 0
    for image in selected:
        # the images a dlopen loads: the dependencies, transitively
        closure = []
        missing_images = []
        queue = [(n, k) for n, k in image.deps]
        seen = set()
        while queue:
            name, kind = queue.pop(0)
            if name in seen:
                continue
            seen.add(name)
            dep = by_install_name.get(name)
            if dep is None:
                if kind != "weak":
                    missing_images.append(name)
                continue
            closure.append(dep)
            queue.extend(dep.deps)
        provided = set(image.own_exports)
        for dep in closure:
            provided |= visible(dep)
        # what the process has loaded anyway
        queue = [args.libsystem]
        loaded = set()
        while queue:
            name = queue.pop(0)
            if name in loaded or name not in by_install_name:
                continue
            loaded.add(name)
            provided |= visible(by_install_name[name])
            queue.extend(n for n, _ in by_install_name[name].deps)
        problems = []
        for name in sorted(set(missing_images)):
            key = (image.label, "image", name)
            if key in allowed:
                used_allowed.add(key)
            else:
                problems.append("no ppc image of the library %s" % name)
        for symbol, weak in sorted(set(image.undefined)):
            if weak or symbol in provided:
                continue
            key = (image.label, symbol)
            if key in allowed:
                used_allowed.add(key)
            else:
                problems.append(symbol)
        if problems:
            failures += len(problems)
            print("%s (%s):" % (image.label, os.path.basename(image.path)))
            for p in problems:
                print("    %s" % p)

    stale = sorted(k for k in allowed - used_allowed if not args.only)
    for key in stale:
        print("allow entry no longer needed: %s" % " ".join(key))
    print("ppc-undefined-symbols: %d slices checked, %d unresolved, %d stale allow entries"
          % (len(selected), failures, len(stale)))
    return 1 if failures or stale else 0


if __name__ == "__main__":
    sys.exit(main())
