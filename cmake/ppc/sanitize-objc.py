#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
#
# sanitize-objc.py <source dir> <destination dir>
#
# Copies the headers and sources of a directory tree, rewriting the two Objective-C constructs that clang
# accepts, GCC does not, and no macro can stand for: the lightweight generics of the collection classes
# and class properties, which become the declarations of their accessors. (The other annotations are
# macros of cmake/ppc/darling-gcc-compat.h.) What is removed is only a type annotation. Files whose text is
# unchanged are not rewritten, so the build only redoes what changed. Copies whose source is gone (a file that
# was moved or deleted) are removed, so that a stale copy cannot shadow the file at its new place.

import os, re, sys

GENERIC_CLASSES = ("NSArray", "NSMutableArray", "NSDictionary", "NSMutableDictionary", "NSSet", "NSMutableSet",
                   "NSCountedSet", "NSOrderedSet", "NSMutableOrderedSet", "NSEnumerator", "NSMapTable",
                   "NSHashTable", "NSOrderedCollectionDifference", "NSOrderedCollectionChange", "NSCache",
                   "NSPointerArray", "NSFastEnumeration", "NSMeasurement",
                   # AppKit's and Core Data's
                   "NSCandidateListTouchBarItem", "NSFetchRequest")
class_re = re.compile(r"\b(?:%s)\s*<" % "|".join(GENERIC_CLASSES))

def strip_generics(text):
    out = []
    pos = 0
    for m in class_re.finditer(text):
        if m.start() < pos:
            continue
        i = m.end()  # just after '<'
        depth = 1
        while i < len(text) and depth:
            c = text[i]
            if c == "<": depth += 1
            elif c == ">": depth -= 1
            elif c in ";{}": depth = -1; break
            i += 1
        if depth != 0:
            continue
        # keep the name, drop the <...>
        out.append(text[pos:m.start()])
        out.append(m.group(0)[:-1].rstrip())
        pos = i
    out.append(text[pos:])
    return "".join(out)

prop_re = re.compile(r"@property\s*\(([^)]*)\)")
PROPERTY_ATTRIBUTES = {"strong": "retain", "weak": "assign", "unsafe_unretained": "assign"}

def fix_property(m):
    words = [w.strip() for w in m.group(1).split(",")]
    return "@property (" + ", ".join(PROPERTY_ATTRIBUTES.get(w, w) for w in words) + ")"

class_property_re = re.compile(r"@property\s*\(([^)]*\bclass\b[^)]*)\)([^;]*);")

def class_property_accessors(m):
    attributes = [a.strip() for a in m.group(1).split(",")]
    declaration = m.group(2).strip()
    # trailing annotations: API_AVAILABLE(...), NS_SWIFT_NAME(...) and the like
    while True:
        stripped = re.sub(r"\s+[A-Z][A-Z0-9_]*(\s*\([^;]*\))?\s*$", "", declaration)
        if stripped == declaration: break
        declaration = stripped
    name = re.search(r"(\w+)\s*$", declaration)
    if name is None or "^" in declaration or "(" in declaration:
        return ""  # a Block or function type: left out, as it was
    kind = declaration[:name.start()].strip()
    name = name.group(1)
    getter, setter = name, "set" + name[0].upper() + name[1:] + ":"
    for a in attributes:
        if a.startswith("getter="): getter = a[len("getter="):].strip()
        if a.startswith("setter="): setter = a[len("setter="):].strip()
    out = "+ (%s) %s;" % (kind, getter)
    if "readonly" not in attributes:
        out += " + (void) %s(%s) %s;" % (setter, kind, name)
    return out

def sanitize(text):
    # The lightweight generics of the collection classes cannot be a macro: <ObjectType> after a class name.
    text = strip_generics(text)
    # Class properties are not known to GCC: they become the declarations of their accessors
    text = class_property_re.sub(class_property_accessors, text)
    # the type parameters named K and V of a category on a generic class
    text = re.sub(r"(?m)^([-+]\s*\(.*)$", lambda m: re.sub(r"\b[KV]\b", "id", m.group(1)), text)
    return text

SUFFIXES = (".h", ".m", ".mm", ".c", ".S", ".s", ".inc", ".def", ".gperf")
SKIPPED_DIRS = ("submodules", "Examples", "test", "tests", ".git")

def walk_error(e):
    sys.stderr.write("sanitize-objc.py: cannot read %s: %s\n" % (e.filename, e.strerror))
    walk_error.count += 1
walk_error.count = 0

def is_loop(path, root):
    # a symlink to a directory that contains it would be walked again and again
    real = os.path.realpath(path)
    return os.path.realpath(root) == real or os.path.realpath(root).startswith(real + os.sep)

def main(src, dst):
    written = set()
    dangling = []
    for root, dirs, files in os.walk(src, followlinks=True, onerror=walk_error):
        dirs[:] = [d for d in dirs if d not in SKIPPED_DIRS
                   and not (os.path.islink(os.path.join(root, d)) and is_loop(os.path.join(root, d), root))]
        rel = os.path.relpath(root, src)
        for f in files:
            path = os.path.join(root, f)
            # os.walk lists a dangling link as a file, whatever it points at: its target is an
            # unpopulated submodule, so what it stands for is not there to copy
            if os.path.islink(path) and not os.path.exists(path):
                dangling.append(path)
                continue
            if not f.endswith(SUFFIXES):
                continue
            with open(path, "rb") as fh:
                data = fh.read().decode("utf-8", "surrogateescape")
            if f.endswith((".h", ".m", ".mm")):
                data = sanitize(data)
            out = os.path.normpath(os.path.join(dst, rel, f))
            written.add(out)
            os.makedirs(os.path.dirname(out), exist_ok=True)
            enc = data.encode("utf-8", "surrogateescape")
            if os.path.exists(out):
                with open(out, "rb") as fh:
                    if fh.read() == enc:
                        continue
            with open(out, "wb") as fh:
                fh.write(enc)
    if dangling:
        sys.stderr.write("sanitize-objc.py: skipped %d dangling symlinks under %s (e.g. %s)\n" % (len(dangling), src, dangling[0]))
    # remove the copies of files that are no longer in the source tree
    for root, dirs, files in os.walk(dst, onerror=walk_error):
        dirs[:] = [d for d in dirs if d not in SKIPPED_DIRS]
        for f in files:
            out = os.path.normpath(os.path.join(root, f))
            if f.endswith(SUFFIXES) and out not in written:
                os.remove(out)
    if not written:
        sys.exit("sanitize-objc.py: no source files to copy under %s (none matched, or all skipped)" % src)

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
