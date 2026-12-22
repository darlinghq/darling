# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers
"""Function-or-data classification of C symbol names from an SDK .tbd, which lists names and nothing else.

Data read as a function reads code bytes as a pointer and a function emitted as data jumps into zeroes, so the
default is a function and data needs a rule. classify() returns (kind, doubtful); doubtful names are listed in
each PR body. kind: func, ptr (zero pointer-size data), string (self-named CFString), vnum (zero double),
vstr (empty char array), blob (64 zero bytes of Swift data).
"""
import re

from swiftkind import swift_kind
from tbd import Fail



def classify(name, framework):
    """name is the full .tbd name, e.g. _kFooKey; framework is the product name of the library that exports it."""
    n = name[1:] if name.startswith("_") else name
    if n.startswith(("$s", "$S")):
        kind = swift_kind(name)
        if kind == "unknown":
            raise Fail("%s: swiftkind cannot place this Swift name" % name)
        # async function pointer records are 8 bytes; other Swift data (descriptors, metadata, witness tables) is 64
        # zero bytes, so a reader of a small header stays inside the object. A real use of a Swift type still fails.
        return {"async_ptr": "ptr", "data": "blob"}.get(kind, "func"), False
    if re.match(r"(?:[a-z][a-z0-9_]*_log)$", n) or re.match(r"g[A-Z]", n):
        return "ptr", False
    # the <Framework>VersionNumber/<Framework>VersionString pair of a framework's version stamp; any other name that
    # merely ends this way (AMSupportGetLibraryVersionString) is a function
    if re.fullmatch(re.escape(framework) + r"Version(Number|String)", n):
        return ("vnum" if n.endswith("Number") else "vstr"), False
    kind = "func"
    if re.match(r"k[A-Z]", n) or (re.search(r"(?:ErrorDomain|Notification|Key)$", n)
                                  and not re.search(r"(?:For|Add|Copy|Remove|Set)(?:Key|Domain)$", n)):
        kind = "string"
    # a double-underscore name or one ending WithKey/FromKey is a function that merely ends in Key
    if kind == "string" and (n.startswith("_") or re.search(r"(?:With|From)Key$", n)):
        kind = "func"
    # a name ending Key whose first word after a short uppercase prefix is a verb (AMFICopyFooSigningKey) is a function;
    # Notification and ErrorDomain names stay data whatever they start with
    verb_key = kind == "string" and n.endswith("Key") and bool(re.match(r"(?:[A-Z]{1,6})?(?:Copy|Create|Get|Set)[A-Z]", n))
    if verb_key:
        kind = "func"
    # k-names may be integers or flags rather than strings; flag-like function names may be integers too
    doubtful = (kind == "string" and not re.search(r"(?:Key|Domain|Notification|Name|Identifier|Path)$", n)) or \
        (kind == "func" and (verb_key or bool(re.search(r"(?:Flag|Flags|Mask|Max|Min|Version)$", n))))
    return kind, doubtful


def apply_probe_kind(kind, doubtful, probe):
    """Folds a guest probe's mapping kind into the name rules: writable or read-only data makes a function a
    pointer; a string name stays a CFSTR (data-ro) or turns doubtful (data-rw); code under any data name turns
    doubtful. A probe hit never clears `doubtful`."""
    if probe in ("data-ro", "data-rw") and kind == "func":
        return "ptr", doubtful
    if probe == "data-rw" and kind == "string":
        return kind, True
    if probe == "exec-mapped" and kind != "func":
        return kind, True
    return kind, doubtful
