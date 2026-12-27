# SPDX-License-Identifier: GPL-3.0-only
# adv.py [--record]: runs every case of adv_*.txt through fwbuild's capture. A case is `### name`, then `@file PATH` blocks (the first
# is CMakeLists.txt), optional `@cfg LINE`s for the library's macos.cfg, and `@expect a.c b.c` (CMake's own list, in order) or
# `@fail TEXT` (the capture must refuse, with TEXT in its message). --record prints what each case gives, for writing new cases.
import concurrent.futures
import os
import re
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, os.environ.get("FWBUILD_DIR") or os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "..", "src", "startup", "mldr", "macos", "fwbuild"))
from capture import capture  # noqa: E402
from util import Fail, read_cfg  # noqa: E402

cases, cur, f = [], None, None
here = os.path.dirname(os.path.abspath(__file__))
MODS = os.path.realpath(os.environ.get("DARLING_CMAKE") or os.path.join(here, "..", "..", "..", "..", "cmake"))  # Darling's cmake/ directory
text = "".join(open(os.path.join(here, n), encoding="utf-8").read() for n in sorted(os.listdir(here)) if n.startswith("adv_") and n.endswith(".txt"))
for line in text.split("\n"):
    if line.startswith("### "):
        cur = {"name": line[4:], "files": {}, "cfg": [], "expect": None, "fail": None}
        cases.append(cur)
        f = None
    elif line.startswith("@file "):
        f = cur["files"].setdefault(line[6:], [])
    elif line.startswith("@cfg "):
        cur["cfg"].append(line[5:])
    elif line.startswith("@expect"):
        cur["expect"] = [x for x in line[7:].strip().split(";")] if ";" in line else line[7:].split()
        cur["expect"] = [x for x in cur["expect"] if x]
    elif line.startswith("@nogt"):
        cur["nogt"] = line[6:]
    elif line.startswith("@fail "):
        cur["fail"] = line[6:]
    elif f is not None:
        f.append(line)

def gt(lib, target, d):
    """The same library through a plain CMake configure (no Darling modules, no capture): the independent reference for a list."""
    w = os.path.join(d, "gt")
    os.makedirs(w)
    with open(os.path.join(w, "CMakeLists.txt"), "w") as fh:
        fh.write("cmake_minimum_required(VERSION 3.13)\nproject(gt NONE)\ninclude(%s)\nadd_subdirectory(%s lib)\n"
                 "get_target_property(SRC %s SOURCES)\nget_target_property(SD %s SOURCE_DIR)\nforeach(s IN LISTS SRC)\n"
                 "  if(NOT IS_ABSOLUTE \"${s}\")\n    set(s \"${SD}/${s}\")\n  endif()\n  message(STATUS \"GT|${s}\")\nendforeach()\n"
                 % (os.path.join(here, "gt_defs.cmake"), lib, target, target))
    r = subprocess.run(["cmake", "-S", w, "-B", os.path.join(d, "gtbuild"), "-DCMAKE_SYSTEM_NAME=Linux"], capture_output=True, universal_newlines=True,
                       env={"PATH": os.environ.get("PATH", "/usr/bin:/bin")})
    out = []
    for line in r.stdout.splitlines():
        if line.startswith("-- GT|"):
            p = os.path.relpath(os.path.normpath(line[6:]), lib)
            if p not in out:
                out.append(p)
    return out


def drift():
    """gt_defs.cmake's add_framework keyword lists must be the real module's."""
    def lists(path):
        m = re.search(r"cmake_parse_arguments\(FRAMEWORK\s+\"([^\"]*)\"\s+\"([^\"]*)\"\s+\"([^\"]*)\"", open(path).read())
        return m.groups()
    real = os.path.join(MODS, "darling_framework.cmake")
    if lists(real) != lists(os.path.join(here, "gt_defs.cmake")):
        sys.exit("FAIL: gt_defs.cmake's add_framework keywords differ from cmake/darling_framework.cmake")


drift()
def run_case(c):
    """(output, ok) of one case, in its own directory so that cases run side by side."""
    d = os.path.realpath(tempfile.mkdtemp(prefix="adv_"))
    lib = os.path.join(d, "lib")
    for p, body in c["files"].items():
        os.makedirs(os.path.dirname(os.path.join(lib, p)), exist_ok=True)
        with open(os.path.join(lib, p), "w") as fh:
            fh.write("\n".join(body).rstrip("\n") + "\n")
    cfg = os.path.join(d, "macos.cfg")
    with open(cfg, "w") as fh:
        fh.write("[library]\nname = X\n" + ("" if any(l.startswith("target") for l in c["cfg"]) else "target = x\n") + "\n".join(c["cfg"]) + "\n")
    try:
        got = [os.path.relpath(p, lib) for p in capture(lib, read_cfg(cfg)["library"], d, lambda t: t, c["name"], MODS)]
        out = "list: " + " ".join(got)
        ok = c["expect"] is not None and got == c["expect"]
        plain = all(l.startswith("target") for l in c["cfg"]) and "nogt" not in c
        if ok and plain:
            tgt = [l.split("=", 1)[1].strip() for l in c["cfg"] if l.startswith("target")] or ["x"]
            ref = gt(lib, tgt[0].replace("_obj", ""), d)
            if ref != got:
                ok, out = False, "list: %s, but a plain CMake configure gives %s" % (" ".join(got), " ".join(ref))
    except Fail as e:
        out = "FAIL: " + str(e).replace("\n", " ")[:200]
        ok = c["fail"] is not None and c["fail"] in str(e)
    shutil.rmtree(d)
    return out, ok


bad = 0
pool = concurrent.futures.ThreadPoolExecutor(int(os.environ.get("JOBS") or os.cpu_count() or 4))
futures = {pool.submit(run_case, c): c for c in cases}
for fut in concurrent.futures.as_completed(futures):
    c = futures[fut]
    out, ok = fut.result()
    if "--record" in sys.argv:
        print("%-28s %s" % (c["name"], out))
    elif not ok:
        bad += 1
        print("FAIL case %s: got %s; wanted %s" % (c["name"], out, ("list: " + " ".join(c["expect"])) if c["expect"] is not None else "failure containing " + repr(c["fail"])))
        if os.environ.get("ADV_STOP"):  # the mutation probes need one failure, not all
            pool.shutdown(wait=False, cancel_futures=True)
            break
if "--record" not in sys.argv:
    if bad:
        sys.exit(1)
    print("%d adversarial cases give CMake's own list or fail loud" % len(cases))
