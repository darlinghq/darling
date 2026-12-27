# SPDX-License-Identifier: GPL-3.0-only
# Framework trees and their backends: Versions/<v>/{<name>,Resources/Info.plist}, Versions/Current, top-level links, resources.
import os
import re
import shutil
from xml.sax.saxutils import escape

from util import GUEST, Fail, one, run, words


def framework_dir(lib):
    """The framework's place under OUT/root, from its install name; nested and private frameworks land where dyld looks."""
    root = os.path.join(lib.ctx.out, "root")
    install = os.path.normpath(lib.install)
    if ".." in lib.install.split("/") or not os.path.isabs(install) or os.path.commonpath([os.path.normpath(root + install), root]) != root:
        raise Fail("%s: install_name %s does not stay under the root" % (lib.name, lib.install))
    m = re.match(r"^(.*\.framework)/Versions/([^/]+)/([^/]+)$", install)
    if not m or m.group(3) != lib.name or m.group(2) != lib.version:
        raise Fail("%s: install_name %s is not <path>.framework/Versions/%s/%s" % (lib.name, lib.install, lib.version, lib.name))
    if not os.path.basename(m.group(1)).startswith(lib.name + "."):
        raise Fail("%s: the framework directory %s is not named after the library" % (lib.name, m.group(1)))
    return root + m.group(1)


def layout(lib, binary, objs):
    fw = framework_dir(lib)
    ver = os.path.join(fw, "Versions", lib.version)
    res = os.path.join(ver, "Resources")
    clean(fw, ver)
    os.makedirs(res)
    shutil.copy2(binary, os.path.join(ver, lib.name))
    os.symlink(lib.version, os.path.join(fw, "Versions", "Current"))
    os.symlink("Versions/Current/" + lib.name, os.path.join(fw, lib.name))
    os.symlink("Versions/Current/Resources", os.path.join(fw, "Resources"))
    parent = re.match(r"^(.*\.framework)/Versions/[^/]+/Frameworks/[^/]+\.framework$", fw)
    if parent:  # a nested framework: its parent gets the Frameworks link, as upstream's darling_framework.cmake makes it
        link = os.path.join(parent.group(1), "Frameworks")
        if not os.path.islink(link):
            os.symlink("Versions/Current/Frameworks", link)
    plist(os.path.join(res, "Info.plist"), lib.name, lib.name, "FMWK", lib.sec)
    for r in lib.sec.get("resource", []):
        src, _, dest = (x.strip() for x in r.partition(">"))
        src = os.path.join(lib.dir, src)
        dest = dest or os.path.basename(src)
        if os.path.isabs(dest) or ".." in dest.split("/"):
            raise Fail("%s: resource destination %s must stay inside Resources" % (lib.name, dest))
        dst = os.path.join(res, dest)
        if os.path.exists(dst):
            raise Fail("%s: resource %s would replace %s (the generated Info.plist, or another resource)" % (lib.name, src, dest))
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        (shutil.copytree if os.path.isdir(src) else shutil.copy2)(src, dst)
    for bname in [k for k in lib.secs if k.startswith("bundle ")]:
        build_backend(lib, bname[7:], lib.secs[bname], res, ver)
    run(["codesign", "-s", "-", "-f", os.path.join(ver, lib.name)], "codesign " + lib.name)
    return os.path.join(ver, lib.name)


def remove(p):
    os.unlink(p) if os.path.islink(p) or not os.path.isdir(p) else shutil.rmtree(p)


def clean(fw, ver):
    """Remove an earlier build of this framework but keep the frameworks nested in it, and the link to them."""
    for top in os.listdir(fw) if os.path.isdir(fw) else []:
        p = os.path.join(fw, top)
        if top == "Frameworks":
            continue
        for v in os.listdir(p) if top == "Versions" else []:
            vp = os.path.join(p, v)
            if vp == ver:
                for e in os.listdir(vp):
                    if e != "Frameworks":
                        remove(os.path.join(vp, e))
            else:
                remove(vp)
        if top != "Versions":
            remove(p)


def plist(path, exe, name, ptype, sec):
    d = {"CFBundleExecutable": exe, "CFBundleName": name, "CFBundleIdentifier": "org.darlinghq.macos." + name,
         "CFBundlePackageType": ptype, "CFBundleInfoDictionaryVersion": "6.0", "CFBundleVersion": "1", "CFBundleShortVersionString": "1.0"}
    for kv in sec.get("plist", []):
        k, _, v = kv.partition("=")
        d[k.strip()] = v.strip()
    body = "".join("\t<key>%s</key>\n\t<string>%s</string>\n" % (escape(k), escape(v)) for k, v in sorted(d.items()))
    with open(path, "w", encoding="utf-8") as f:
        f.write('<?xml version="1.0" encoding="UTF-8"?>\n<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" '
                '"http://www.apple.com/DTDs/PropertyList-1.0.dtd">\n<plist version="1.0">\n<dict>\n%s</dict>\n</plist>\n' % body)


def build_backend(lib, name, sec, res, ver):
    """A backend is a SHARED dylib (as upstream add_backend builds it) at <Resources>/<dest>/Contents/MacOS/<executable>, installed
    under the framework's install path and linked against the framework binary."""
    ctx = lib.ctx
    rel = one(sec, "dest", name)
    if os.path.isabs(rel) or ".." in rel.split("/"):
        raise Fail("%s: backend destination %s must stay inside Resources" % (lib.name, rel))
    dest = os.path.join(res, rel)
    exe = one(sec, "executable", os.path.splitext(name)[0])
    os.makedirs(os.path.join(dest, "Contents", "MacOS"))
    files = [os.path.normpath(os.path.join(lib.dir, p)) for p in sec.get("source", [])]
    for p in files:
        if not os.path.isfile(p):
            raise Fail("%s backend %s: missing %s" % (lib.name, name, p))
    bo = lib.compile(files, "obj-" + exe) if files else []
    out = os.path.join(dest, "Contents", "MacOS", exe)
    install = "%s/Resources/%s/Contents/MacOS/%s" % (os.path.dirname(lib.install), rel, exe)
    run(["clang", "-arch", GUEST["arch"], "-dynamiclib", "-nostdlib", "-mmacosx-version-min=11.0", "-install_name", install, "-Wl,-no_fixup_chains",
         "-Wl,-not_for_dyld_shared_cache", "-L" + ctx.ls, "-lSystem", os.path.join(ver, lib.name)] + [lib.sub(f) for f in words(sec, "ldflags")]
        + bo + ["-o", out], "link backend " + name)
    run(["codesign", "-s", "-", "-f", out], "codesign backend " + name)
    plist(os.path.join(dest, "Contents", "Info.plist"), exe, name, "BNDL", sec)
