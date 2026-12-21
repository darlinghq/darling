#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
#
# sanitize-objc.py <source dir> <destination dir>
#
# Copies the headers and sources of a directory tree (following symlinked directories, as framework-include is
# made of them, and skipping links whose target is absent), rewriting the two Objective-C constructs that clang
# accepts, GCC does not, and no macro can stand for: the lightweight generics of the collection classes
# and class properties, which become the declarations of their accessors. (The other annotations are
# macros of cmake/ppc/darling-gcc-compat.h.) What is removed is only a type annotation. Files whose text is
# unchanged are not rewritten, so the build only redoes what changed. Copies whose source is gone (a file that
# was moved or deleted) are removed, but only when something was copied, so that a stale copy cannot shadow the file at its new place.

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

def parents_of(path):
    while True:
        yield path
        up = os.path.dirname(path)
        if up == path:
            return
        path = up

def file_id(path):
    st = os.stat(path)
    return (st.st_dev, st.st_ino)

def main(src, dst):
    written = set()
    skipped = []  # (path, reason) of every file or directory that could not be read

    def src_error(e):
        walk_error(e)
        skipped.append((e.filename, e.strerror))

    # the directories above each directory of the walk: a symlink to one of them is a loop, and the
    # ancestors of src itself are included so that a link to / is not walked
    try:
        above = {src: frozenset(file_id(p) for p in parents_of(os.path.realpath(src)))}
    except OSError as e:
        sys.exit("sanitize-objc.py: cannot read %s: %s" % (src, e.strerror))
    for root, dirs, files in os.walk(src, followlinks=True, onerror=src_error):
        keep = []
        for d in dirs:
            path = os.path.join(root, d)
            if d in SKIPPED_DIRS:
                continue
            try:
                ident = file_id(path)
            except OSError as e:
                src_error(e)
                continue
            if ident in above[root]:
                sys.stderr.write("sanitize-objc.py: not following %s, it leads back into a directory above it\n" % path)
                continue
            above[path] = above[root] | {ident}
            keep.append(d)
        dirs[:] = keep
        rel = os.path.relpath(root, src)
        for f in files:
            if not f.endswith(SUFFIXES):
                continue
            path = os.path.join(root, f)
            try:
                with open(path, "rb") as fh:
                    data = fh.read().decode("utf-8", "surrogateescape")
            except OSError as e:
                # a link to a file of an unpopulated submodule, or one that cannot be read
                skipped.append((path, e.strerror))
                continue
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
    if skipped:
        sys.stderr.write("sanitize-objc.py: the copy of %s is PARTIAL: %d file%s or director%s could not be read (usually links into an unpopulated submodule), e.g. %s: %s; no copy is removed\n"
                         % (src, len(skipped), "" if len(skipped) == 1 else "s", "y" if len(skipped) == 1 else "ies", skipped[0][0], skipped[0][1]))
    # Nothing copied is a wrong or emptied source, and must not be taken for a reason to delete what is under dst.
    if not written:
        sys.exit("sanitize-objc.py: no source files to copy under %s (none matched, or all skipped); %s left as it is" % (src, dst))
    # Remove the copies of files that are no longer in the source tree; after a partial run they may be
    # copies of files the source still has.
    if skipped:
        return
    for root, dirs, files in os.walk(dst, onerror=walk_error):
        dirs[:] = [d for d in dirs if d not in SKIPPED_DIRS]
        for f in files:
            out = os.path.normpath(os.path.join(root, f))
            if f.endswith(SUFFIXES) and out not in written:
                os.remove(out)

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
