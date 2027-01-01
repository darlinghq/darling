# SPDX-License-Identifier: GPL-3.0-only
# Shared by fwbuild.py and layout.py: errors, running tools, the macos.cfg reader, symbol lists.
import os
import re
import shlex
import subprocess

KEYS = {"name", "kind", "arch", "version", "target", "set", "off", "allow", "install_name",
        "current_version", "compat_version", "define", "include", "sysinclude", "cflags", "cxxflags", "objcflags", "ldflags", "deps", "reexport",
        "upward", "exclude", "add", "file", "resource", "plist", "exports"}
BUNDLE_KEYS = {"source", "dest", "executable", "plist", "ldflags"}
# GUEST holds the guest's architecture facts in one place, whatever the host is: arm64, or what --arch says (set_guest, before anything is built)
GUESTS = {"arm64": "aarch64", "x86_64": "x86_64"}
GUEST = {"arch": "arm64", "processor": GUESTS["arm64"]}
HOST_ARCH_SH = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "host", "host_arch.sh")


class Fail(Exception):
    pass


def run(cmd, what):
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
    if r.returncode:
        raise Fail("%s failed:\n%s\n%s" % (what, " ".join(shlex.quote(c) for c in cmd), r.stdout.rstrip()))
    return r.stdout


def set_guest(arch):
    if arch not in GUESTS:
        raise Fail("--arch %s: a guest is one of %s" % (arch, ", ".join(sorted(GUESTS))))
    GUEST.update(arch=arch, processor=GUESTS[arch])


def host_arch():
    """HOST_ARCH from the environment, else from host/host_arch.sh (the machine this python runs on, so x86_64 under Rosetta)."""
    return os.environ.get("HOST_ARCH") or run(["/bin/sh", "-c", '. "$1" && echo "$HOST_ARCH"', "sh", HOST_ARCH_SH], "host_arch.sh").strip()


def read_cfg(path):
    """[library] and [bundle NAME] sections of key = value lines; a repeated key is a list. Unknown keys are errors."""
    secs, cur, allowed = {}, None, KEYS
    with open(path, encoding="utf-8") as f:
        for n, raw in enumerate(f, 1):
            line = re.sub(r"(^|\s)#.*$", "", raw).strip()
            if not line:
                continue
            if line.startswith("["):
                name = line.strip("[]").strip()
                cur, allowed = secs.setdefault(name, {}), BUNDLE_KEYS if name.startswith("bundle ") else KEYS
            elif "=" in line and cur is not None:
                k, v = (x.strip() for x in line.split("=", 1))
                if k not in allowed:
                    raise Fail("%s:%d: unknown key %r" % (path, n, k))
                cur.setdefault(k, []).append(v)
            else:
                raise Fail("%s:%d: cannot parse %r" % (path, n, line))
    if "library" not in secs:
        raise Fail("%s: no [library] section" % path)
    return secs


def one(sec, key, default=None):
    v = sec.get(key)
    if v is None:
        if default is None:
            raise Fail("macos.cfg: %s is required" % key)
        return default
    if len(v) != 1:
        raise Fail("macos.cfg: %s given %d times" % (key, len(v)))
    return v[0]


def words(sec, key):
    return [w for v in sec.get(key, []) for w in shlex.split(v)]


def nm(path, flags):
    return [l.split()[-1] for l in run(["nm", flags, path], "nm").splitlines() if l.strip() and not l.rstrip().endswith(":")]


def tbd_symbols(tbd):
    with open(tbd, encoding="utf-8") as f:
        syms = []
        for m in re.finditer(r"symbols:\s*\[(.*?)\]", f.read(), re.S):
            syms += [x.strip() for x in m.group(1).split(",") if x.strip()]
    return set(syms)


def write_tbd(path, install, syms):
    with open(path, "w") as f:
        f.write("--- !tapi-tbd\ntbd-version:     4\ntargets:         [ %s-macos ]\ninstall-name:    '%s'\ncurrent-version: 1\nexports:\n"
                "  - targets:         [ %s-macos ]\n    symbols:         [ %s ]\n...\n" % (GUEST["arch"], install, GUEST["arch"], ", ".join(sorted(syms))))




def same_symbols(what, a, b):
    if set(a) != set(b):
        raise Fail("%s export different symbols: %s" % (what, sorted(set(a) ^ set(b))[:8]))
