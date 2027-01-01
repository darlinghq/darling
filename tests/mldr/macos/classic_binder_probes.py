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

# A defect that the positive runs show is shown by the guests themselves: each guest compares a bound or slid value with one that came another way
# (its pc, or another binder path) BEFORE it uses it, and on a difference writes "CLASSIC_BAD <place> got=<hex> want=<hex>" and ends with status 0
# (classic_binder_report_*.s), so the run fails with that line and the crash never comes. A probe names the place it expects; a run that fails with
# another text, or by a signal, is named and is not a kill. The places were derived from the code and are NOT SEEN YET in a run.
CB = "CLASSIC_BAD "
# A probe that removes a check names the row of classic_binder_run.sh that must fail, as "neg <row> (" (the FAIL text of expect_bad), so that a row
# that went red for another reason is not counted. Entries: (file, code, defect, target[, expected text of the host's refusal[, why a crash is the expected outcome]]). A defect that removes a check whose
# row in classic_binder_run.sh wants the refusal with its own text is killed by that row, and needs no expected text here.
MUTS = [
    ("binder.c", "if (img->arch->big_endian) {", "if (!img->arch->big_endian) {", "i386", CB),
    # no row reaches it (the rows are refusals); which guest value goes wrong first is not derived, so any place of the guests counts
    ("binder.c", "classic_local_relocs(img);", "if (0) classic_local_relocs(img);", "i386", CB + "lib_loc_ptr"),
    # rows loc_*, bad_loc, scattered_loc, locrel_trunc reach classic_local_relocs too; the defect is shown by the library's own pointer
    ("binder.c", "classic_ext_relocs(img, libs, nlibs);", "if (0) classic_ext_relocs(img, libs, nlibs);", "ppc", CB + "indirect_vs_ext_pairptr"),
    # the rows scattered_ext, bad_ext, ext_* reach classic_ext_relocs as well; the defect is shown by a pointer bound by the indirect path against one bound as external
    ("binder.c", "classic_indirect_ptrs(img, libs, nlibs);", "if (0) classic_indirect_ptrs(img, libs, nlibs);", "i386", CB + "jump_stub_opcode"),
    # the 5-byte jump stubs are bound in classic_indirect_ptrs, so the jump guest shows it first; rows ind_* reach the function
    ("binder.c", "if (is_stub) die_kind(\"bind\", \"local indirect stub unsupported\");\n\t\t\t\tif (img->slide) rebase32(img, where, img->slide);",
     "if (is_stub) die_kind(\"bind\", \"local indirect stub unsupported\");", "i386", CB + "nl_loc"),
    # no row reaches it: the row stub_local_ind is the refusal of a local stub, not the slide of a local pointer; the library's nl_loc shows it
    ("binder.c", "where[0] = 0xe9;", "where[0] = 0xf4;", "i386", CB + "jump_stub_opcode"),
    # no row reaches it, the jump guest reads the opcode of the stub before the call
    ("binder.c", 'if (nl[4] & 0xe0u) die_kind("bind", "unsupported relocation symbol type");', ";", "ppc", "neg sym_stab ("),   # first of sym_stab, sym_abs, sym_undef_local (the one that runs first)
    ("binder.c", 'if (img->mh_flags & MH_SPLIT_SEGS) die_kind("bind", "split segments unsupported");', ";", "ppc", "neg split_segs ("),
    ("binder.c", 'if (!(img->mh_flags & MH_TWOLEVEL)) die_kind("bind", "flat namespace unsupported");', ";", "ppc", "neg flat ("),
    ("binder.c", 'if (r_addr & R_SCATTERED) die_kind("bind", "scattered relocations unsupported");', ";", "ppc", "neg scattered_ext ("),
    ("binder.c", 'if (r_addr & R_SCATTERED) die_kind("rebase", "scattered relocations unsupported");', ";", "i386", "neg scattered_loc ("),
    ("binder.c", "if (!s->mapped || slid < s->vmaddr || slid - s->vmaddr >= s->vmsize) continue;\n\t\tif (s->vmsize - (slid - s->vmaddr) < 4) continue;",
     "if (!s->mapped || slid < s->vmaddr || slid - s->vmaddr > s->vmsize) continue;\n\t\tif (s->vmsize - (slid - s->vmaddr) < 4) break;", "ppc", "rebase relocation outside mapped segment"),
    # the rows ext_oob and ext_straddle end in the same text with and without the defect; only a valid relocation at the start of the segment behind
    # another one shows it: the first word of the library's __XDATA, which starts where __DATA ends, so the host refuses a valid library
    ("binder.c", "uint64_t slid = img->reloc_base + r_addr + img->slide;", "uint64_t slid = r_addr + img->slide;", "ppc", "rebase relocation outside mapped segment"),
    # no row reaches it (every row refuses anyway): the valid library, whose first segment starts at 0x10000, is refused, with the text of a relocation outside
    ("binder.c", 'if (is_stub && !jump5) die_kind("bind", "unsupported writable stub section");', ";", "i386", "neg stub_bad_w ("),
    ("binder.c", 'if (is_stub) die_kind("bind", "local indirect stub unsupported");', ";", "i386", "neg stub_local_ind ("),
    ("binder.c", 'if (!ext || pcrel || len != 2 || rtype != 0) die_kind("bind", "unsupported external relocation");', ";", "ppc", "neg bad_ext ("),   # first of bad_ext, ext_nonext (the one that runs first)
    ("binder.c", 'if (ext || pcrel || len != 2 || rtype != 0) die_kind("rebase", "unsupported local relocation");', ";", "i386", "neg bad_loc ("),   # first of bad_loc, loc_pcrel, loc_ext, loc_len (the one that runs first)
    ("binder.c", 'if (img->nextrel && (img->mh_flags & MH_PREBOUND)) die_kind("bind", "prebound image with external relocations unsupported");', ";", "ppc", "neg prebound ("),
    ("binder.c", 'if (ord >= 0xfeu) die_kind("bind", "special classic ordinal unsupported");', ";", "ppc", "neg special_ord ("),
]

TIMEOUT = int(os.environ.get("CLASSIC_PROBE_TIMEOUT", "900"))   # seconds for one run of the suite

def judge(rc, out, expect=None, crash_note=None, timed_out=False):
    """Verdict of one run of classic_binder_run.sh with a defect planted: None = killed, else a text that names why it is not.
    A host that ends with an error counts as a kill only when it is a deliberate refusal: status 70 and the text the probe expects.
    A signal (128 and above, or negative), the time limit and a refusal with another text are named and are not kills, unless the probe
    says in `crash_note` why a crash is the outcome it expects."""
    if timed_out:
        return "NOT A KILL: ended by the time limit (%d s)" % TIMEOUT
    lines = out.strip().splitlines()
    if rc == 0 and lines and lines[-1].startswith("classic_binder") and "OK" in lines[-1]:
        return "SURVIVED"
    if re.search(r"\d: (fatal )?error:", out):
        return "BROKEN BUILD"
    if not expect:       # after the green end: the run without a defect (the baseline) has no expected text
        return "PROBE HAS NO EXPECTED TEXT"
    m = re.search(r"^FAIL: host run: rc=(-?\d+): ?(.*)$", out, re.M)
    if m:
        hrc, text = int(m.group(1)), m.group(2)
        if hrc == 70:
            if expect and expect in text:
                return None
            if expect:
                return "NOT A KILL: the host refused with status 70 but with another text: '%s' (expected '%s')" % (text, expect)
            return "NOT A KILL: the host refused with status 70 ('%s') but the probe names no expected text" % text
        if hrc >= 128 or hrc < 0:
            if crash_note:
                return None
            return "NOT A KILL: the host ended by signal %d ('%s')" % (hrc - 128 if hrc >= 128 else -hrc, text)
        return "NOT A KILL: the host ended with status %d ('%s')" % (hrc, text)
    fm = re.search(r"^FAIL: .*$", out, re.M)
    if fm:
        if expect and expect not in fm.group(0):
            return "NOT A KILL: the run failed with another text: '%s' (expected '%s')" % (fm.group(0)[:160], expect)
        return None          # a check of the run named the defect (a wrong result with its own text, or a row that wants a refusal with its text)
    return "ENDED WITHOUT A FAIL LINE (rc=%d): %s" % (rc, lines[-1][:120] if lines else "no output")

def selftest():
    """The judging, on canned output: no host, no build."""
    ok = "classic_binder OK"
    cases = [
        ("status 70 with the expected text is a kill", judge(1, "FAIL: host run: rc=70: launcher: bind symbol not found", "symbol not found"), None),
        ("status 70 with another text is not", judge(1, "FAIL: host run: rc=70: launcher: bind relocation outside mapped segment", "symbol not found"), "NOT A KILL"),
        ("status 70 when the probe names no text is not", judge(1, "FAIL: host run: rc=70: launcher: bind x", None), "PROBE HAS NO"),
        ("a signal (139) is not", judge(1, "FAIL: host run: rc=139: ", "symbol not found"), "NOT A KILL"),
        ("a signal is a kill when the probe says why a crash is expected", judge(1, "FAIL: host run: rc=139: ", "x", "the guest jumps to 0"), None),
        ("a negative status (Python's signal form) is not", judge(-11, "FAIL: host run: rc=-11: ", "x"), "NOT A KILL"),
        ("the time limit is not", judge(0, "", "x", None, True), "NOT A KILL"),
        ("no output at all is not", judge(70, "", "x"), "ENDED WITHOUT"),
        ("a wrong result named by a check is a kill", judge(4, "FAIL: ppc jit hello", "ppc jit hello"), None),
        ("a guest's own line with the expected place is a kill", judge(4, "FAIL: ppc jit pie: 'CLASSIC_BAD ext_plus4 got=00000004 want=00013f18'", "CLASSIC_BAD ext_plus4"), None),
        ("a guest's own line with another place is not", judge(4, "FAIL: ppc jit pie: 'CLASSIC_BAD nl_loc got=0 want=1'", "CLASSIC_BAD ext_plus4"), "NOT A KILL"),
        ("a probe without expected text is refused", judge(4, "FAIL: x", None), "PROBE HAS NO EXPECTED TEXT"),
        ("a row that is red for another reason is not a kill", judge(4, "FAIL: neg flat (hello_ppc): rc=0", "neg sym_stab ("), "NOT A KILL"),
        ("a green run is a survivor", judge(0, ok, "x"), "SURVIVED"),
        ("a green run without an expected text (the baseline) is a survivor", judge(0, ok), "SURVIVED"),
    ]
    bad = 0
    for what, got, want in cases:
        good = got is None if want is None else (got is not None and got.startswith(want))
        print(("ok      " if good else "WRONG   ") + what + ("" if good else " (got %r)" % (got,)))
        bad += not good
    print("selftest %s" % ("failed" if bad else "ok"))
    sys.exit(1 if bad else 0)

ONLY = os.environ.get("CLASSIC_PROBE_TARGET", "")   # "ppc": only the probes that the ppc part of the run shows, no fex_host built or run (SKIP_I386 for the run)

def build_and_run(target, expect=None, crash_note=None):
    base_ppc = os.environ.get("PPC_HOST", os.path.join(PPC_OUT, "build", "ppcg_host"))
    base_fex = os.environ.get("FEX_HOST", os.path.join(REPO, "build-macos", "fex_host_bin", "fex_host"))
    probe_fex = os.path.join(OUT, "fex_host_probe")
    probe_ppc_out = os.path.join(OUT, "ppc_build")
    env = dict(os.environ, CORES="jit", OUT=os.path.join(OUT, "run"), FEX_OUT=FEX_OUT, SKIP_BUILD="1")
    if ONLY == "ppc":
        env["SKIP_I386"] = "1"
        target = "ppc" if target != "i386" else "none"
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
        env.setdefault("FEX_HOST", base_fex)  # unused with SKIP_I386
    try:
        r = subprocess.run(["bash", os.path.join(HERE, "classic_binder_run.sh")], env=env, capture_output=True, text=True, timeout=TIMEOUT)
    except subprocess.TimeoutExpired:
        build_and_run.last = ""
        return judge(0, "", expect, crash_note, True)
    out = r.stdout + r.stderr
    build_and_run.last = out
    return judge(r.returncode, out, expect, crash_note)

def copy_scratch():
    for n in os.listdir(MLDR):
        src = os.path.join(MLDR, n)
        if os.path.isfile(src):
            shutil.copy2(src, os.path.join(SCRATCH, n))
    # gmem.h includes host/ha_page.h: the host header folder belongs to the copy
    shutil.copytree(os.path.join(MLDR, "host"), os.path.join(SCRATCH, "host"), dirs_exist_ok=True)

def main():
    if sys.argv[1:] == ["--selftest"]:
        selftest()
    os.makedirs(SCRATCH, exist_ok=True)
    bad = 0
    ran = 0
    # the run without a defect first: a probe only means something when the same run is green (both hosts are built from the unchanged copy)
    copy_scratch()
    base = build_and_run("ppc" if ONLY == "ppc" else "both")
    print("BASELINE " + ("green" if base == "SURVIVED" else "NOT GREEN: " + str(base)))
    if base != "SURVIVED":
        print("last lines of the baseline run:\n" + "\n".join(getattr(build_and_run, "last", "").strip().splitlines()[-6:]))
    if base != "SURVIVED":
        raise SystemExit("the run without a defect is not green: no probe counts")
    for f, old, new, target, *rest in MUTS:
        expect = rest[0] if rest else None
        crash_note = rest[1] if len(rest) > 1 else None
        if sys.argv[1:] and sys.argv[1] not in old:
            continue
        if ONLY == "ppc" and target != "ppc":
            continue
        copy_scratch()
        p = os.path.join(SCRATCH, f)
        txt = open(p).read()
        if txt.count(old) != 1:
            raise SystemExit("probe site not found exactly once: " + old)
        open(p, "w").write(txt.replace(old, new))
        v = build_and_run(target, expect, crash_note)
        print(("KILLED   (FAIL line) " if v is None else "PROBLEM  ") + old + ("" if v is None else " -> " + v))
        bad += v is not None
        ran += 1
    print("%d probes, %d problems" % (ran, bad))
    if not ran:
        raise SystemExit("no probe ran: nothing is shown")
    sys.exit(1 if bad else 0)

main()
