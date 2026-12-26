#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Mutation probes for the classic 32-bit binder: mutate scratch copies of src/startup/mldr/macos and verify classic_binder_run.sh fails."""
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
MLDR = os.path.join(REPO, "src", "startup", "mldr", "macos")
OUT = os.environ.get("OUT", os.path.join(REPO, "build-macos", "classic_probe"))
SCRATCH = os.path.join(OUT, "mldr")
PPC_OUT = os.environ.get("PPC_OUT", os.path.join(REPO, "build-macos", "ppc"))
FEX_OUT = os.environ.get("FEX_OUT", os.path.join(REPO, "build-macos", "fex"))

MUTS = [
    ("binder.c", "if (img->arch->big_endian) {", "if (!img->arch->big_endian) {", "i386"),
    ("binder.c", "classic_local_relocs(img);", "if (0) classic_local_relocs(img);", "i386"),
    ("binder.c", "classic_ext_relocs(img, libs, nlibs);", "if (0) classic_ext_relocs(img, libs, nlibs);", "ppc"),
    ("binder.c", "classic_indirect_ptrs(img, libs, nlibs);", "if (0) classic_indirect_ptrs(img, libs, nlibs);", "i386"),
    ("binder.c", "if (is_stub) die_kind(\"bind\", \"local indirect stub unsupported\");\n\t\t\t\tif (img->slide) rebase32(img, where, img->slide);",
     "if (is_stub) die_kind(\"bind\", \"local indirect stub unsupported\");", "i386"),
    ("binder.c", "where[0] = 0xe9;", "where[0] = 0xf4;", "i386"),
    ("binder.c", 'if (nl[4] & 0xe0u) die_kind("bind", "unsupported relocation symbol type");', ";", "ppc"),
    ("binder.c", 'if (img->mh_flags & MH_SPLIT_SEGS) die_kind("bind", "split segments unsupported");', ";", "ppc"),
    ("binder.c", 'if (!(img->mh_flags & MH_TWOLEVEL)) die_kind("bind", "flat namespace unsupported");', ";", "ppc"),
    ("binder.c", 'if (r_addr & R_SCATTERED) die_kind("bind", "scattered relocations unsupported");', ";", "ppc"),
    ("binder.c", 'if (r_addr & R_SCATTERED) die_kind("rebase", "scattered relocations unsupported");', ";", "i386"),
    ("binder.c", "if (!s->mapped || slid < s->vmaddr || slid - s->vmaddr >= s->vmsize) continue;\n\t\tif (s->vmsize - (slid - s->vmaddr) < 4) continue;",
     "if (!s->mapped || slid < s->vmaddr || slid - s->vmaddr > s->vmsize) continue;\n\t\tif (s->vmsize - (slid - s->vmaddr) < 4) break;", "ppc"),
    ("binder.c", "uint64_t slid = img->reloc_base + r_addr + img->slide;", "uint64_t slid = r_addr + img->slide;", "ppc"),
    ("binder.c", 'if (is_stub && !jump5) die_kind("bind", "unsupported writable stub section");', ";", "i386"),
    ("binder.c", 'if (is_stub) die_kind("bind", "local indirect stub unsupported");', ";", "i386"),
    ("binder.c", 'if (!ext || pcrel || len != 2 || rtype != 0) die_kind("bind", "unsupported external relocation");', ";", "ppc"),
    ("binder.c", 'if (ext || pcrel || len != 2 || rtype != 0) die_kind("rebase", "unsupported local relocation");', ";", "i386"),
    ("binder.c", 'if (ord >= 0xfeu) die_kind("bind", "special classic ordinal unsupported");', ";", "ppc"),
]

def build_and_run(target):
    base_ppc = os.environ.get("PPC_HOST", os.path.join(PPC_OUT, "build", "ppcg_host"))
    base_fex = os.environ.get("FEX_HOST", os.path.join(REPO, "build-macos", "fex_host_bin", "fex_host"))
    probe_fex = os.path.join(OUT, "fex_host_probe")
    probe_ppc_out = os.path.join(OUT, "ppc_build")
    env = dict(os.environ, CORES="jit", OUT=os.path.join(OUT, "run"), FEX_OUT=FEX_OUT, SKIP_BUILD="1")
    if target in ("i386", "both"):
        r = subprocess.run(["env", "BUILD_ONLY=1", f"OUT={FEX_OUT}", f"HOST_OUT={probe_fex}", f"MLDR_DIR={SCRATCH}",
                            "bash", os.path.join(REPO, "src/startup/mldr/emu/fex/macos/run.sh")], capture_output=True, text=True)
        if r.returncode != 0:
            return "BROKEN BUILD (fex_host): " + r.stderr[-300:]
        env["FEX_HOST"] = os.path.join(probe_fex, "fex_host")
        env["PPC_HOST"] = base_ppc
    if target in ("ppc", "both"):
        dsrc = os.environ.get("DOLPHIN_PPC_SRC", os.path.join(PPC_OUT, "dolphin-ppc"))
        r = subprocess.run(["env", "BUILD_ONLY=1", f"OUT={probe_ppc_out}", f"DOLPHIN_PPC_SRC={dsrc}",
                            "PPC_EXTRA_TARGETS=ppcg_host", f"PPCG_MLDR_DIR={SCRATCH}",
                            "bash", os.path.join(REPO, "src/startup/mldr/emu/ppc/macos/run.sh")], capture_output=True, text=True)
        if r.returncode != 0:
            return "BROKEN BUILD (ppcg_host): " + r.stderr[-300:]
        env["PPC_HOST"] = os.path.join(probe_ppc_out, "build", "ppcg_host")
        env.setdefault("FEX_HOST", base_fex)
    r = subprocess.run(["bash", os.path.join(HERE, "classic_binder_run.sh")], env=env, capture_output=True, text=True)
    out = r.stdout + r.stderr
    if r.returncode == 0 or "classic_binder OK" in out:
        return "SURVIVED"
    if re.search(r"\d: (fatal )?error:", out):
        return "BROKEN BUILD"
    return None

def main():
    os.makedirs(SCRATCH, exist_ok=True)
    bad = 0
    ran = 0
    for f, old, new, target in MUTS:
        if sys.argv[1:] and sys.argv[1] not in old:
            continue
        for n in os.listdir(MLDR):
            src = os.path.join(MLDR, n)
            if os.path.isfile(src):
                shutil.copy2(src, os.path.join(SCRATCH, n))
        p = os.path.join(SCRATCH, f)
        txt = open(p).read()
        if txt.count(old) != 1:
            raise SystemExit("probe site not found exactly once: " + old)
        open(p, "w").write(txt.replace(old, new))
        v = build_and_run(target)
        print(("KILLED   " if v is None else "PROBLEM  ") + old + ("" if v is None else " -> " + v))
        bad += v is not None
        ran += 1
    print("%d probes, %d problems" % (ran, bad))
    sys.exit(1 if bad else 0)

main()
