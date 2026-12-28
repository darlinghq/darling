#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Mutation probes for mldr/gmem.c: every mutant must fail tests/gmem_run.sh (nonzero exit, crash or timeout).
Run with python3 -I. Exit 1 if the baseline fails or any mutant survives."""
import os, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
MLDR = os.path.join(HERE, "..", "..", "..", "src", "startup", "mldr", "macos")
SRC = open(os.path.join(MLDR, "gmem.c")).read()

# (name, old, new); old must occur exactly once
M = [
 ("del init EBUSY", "if (g_tab) return GMEM_EBUSY;", ""),
 ("del init alignment", "if (!size || ((base | size) & (GMEM_HOST_PAGE - 1))) return GMEM_EINVAL;", ""),
 ("del init overflow", "if (base + size < base) return GMEM_EOVERFLOW;", ""),
 ("del init base mismatch", "if ((uint64_t)w != base) {", "if (0) {"),
 ("del range zero length", "!len || ((a | len)", "((a | len)"),
 ("del range alignment", "((a | len) & (GMEM_PAGE - 1))) return GMEM_EINVAL;", "0) return GMEM_EINVAL;"),
 ("del range overflow", "if (a + len < a) return GMEM_EOVERFLOW;\n\tif (a < g_base", "if (a < g_base"),
 ("del range window", "if (a < g_base || a + len > g_base + g_size) return GMEM_ERANGE;\n\treturn 0;", "return 0;"),
 ("del map prot/flags", "if ((prot & ~PERM) || (flags & ~(GMEM_MAP_SHARED | GMEM_MAP_PRIVATE | GMEM_MAP_ANON))) return GMEM_EINVAL;", ""),
 ("del map vis exactly one", "if (vis != GMEM_MAP_SHARED && vis != GMEM_MAP_PRIVATE) return GMEM_EINVAL;", ""),
 ("del map anon shared", "if (anon && vis == GMEM_MAP_SHARED) return GMEM_EINVAL;", ""),
 ("del map file offset", "if (!anon && (off < 0 || (off & (GMEM_PAGE - 1)))) return GMEM_EINVAL;", ""),
 ("del map shared alignment", "if (vis == GMEM_MAP_SHARED && ((addr | len | (uint64_t)off) & (GMEM_HOST_PAGE - 1))) return GMEM_EINVAL;", ""),
 ("del map overlap", "if (g_tab[i] & S_MAP) return GMEM_EEXIST;", ""),
 ("del map wx check", "r = wx_check(&o);\n\tif (r) return r;\n\tchanged(o.i0 / HP_PAGES, (o.i1 - 1) / HP_PAGES);\n\tr = vis", "changed(o.i0 / HP_PAGES, (o.i1 - 1) / HP_PAGES);\n\tr = vis"),
 ("del protect prot check", "if (!g_tab || (prot & ~PERM)) return GMEM_EINVAL;", "if (!g_tab) return GMEM_EINVAL;"),
 ("del protect unmapped", "if (!(g_tab[i] & S_MAP)) return GMEM_ENOMEM;", ""),
 ("del protect wx check", "r = wx_check(&o);\n\tif (r) return r;\n\tchanged(o.i0 / HP_PAGES, (o.i1 - 1) / HP_PAGES);\n\tr = sync_prot(o.i0", "changed(o.i0 / HP_PAGES, (o.i1 - 1) / HP_PAGES);\n\tr = sync_prot(o.i0"),
 ("del unmap shared guard", "if (shr && in != HP_PAGES) return GMEM_EINVAL;", ""),
 ("del check unmapped", "if (!(s & S_MAP)) return GMEM_EFAULT;", ""),
 ("del check access", "if ((s & access) != access) return GMEM_EACCES;", ""),
 ("del check overflow", "if (addr + len < addr) return GMEM_EOVERFLOW;", ""),
 ("del check window", "if (addr < g_base || addr + len > g_base + g_size) return GMEM_ERANGE;\n\tfor", "for"),
 ("del query window", "if (addr < g_base || addr >= g_base + g_size) return GMEM_ERANGE;", ""),
 ("no zero fill on partial unmap", "zero_range(g_base + i * GMEM_PAGE, GMEM_PAGE);", ""),
 ("union is AND", "u |= s & PERM;", "u = n == 1 ? (s & PERM) : (u & s & PERM);"),
 ("union ignores W", "u |= s & PERM;", "u |= s & (PERM & ~GMEM_PROT_WRITE);"),
 ("selfwx only for exact W|X", "(s & (GMEM_PROT_WRITE | GMEM_PROT_EXEC)) == (GMEM_PROT_WRITE | GMEM_PROT_EXEC)) *selfwx", "(s & PERM) == (GMEM_PROT_WRITE | GMEM_PROT_EXEC)) *selfwx"),
 ("selfwx never", "*selfwx = 1;", ""),
 ("union W+X ignores selfwx", "&& !selfwx) return GMEM_EWXUNION;", ") return GMEM_EWXUNION;"),
 ("host page never released", "if (!newm) {", "if (0) {"),
 ("no temp W for zero fill", "if (!(old & GMEM_PROT_WRITE)) {", "if (0) {"),
 ("no final mprotect after unmap", "if (cur != nw) {", "if (0) {"),
 ("copy-in without temp RW", "r = sync_prot(h0, h1, o, 1);\n\t\tfor", "r = 0;\n\t\tfor"),
 ("file offset ignored", "off + (long)n);", "(long)n);"),
 ("no EOF zero tail (EOF is error)", "if (k <= 0) { if (k < 0) r = k; break; }", "if (k <= 0) { r = GMEM_EINVAL; break; }"),
 ("no zero after failed copy", "else zero_range(a, len);", "else {}"),
 ("no rollback after failed protect", "return sync_prot(o.i0 / HP_PAGES, (o.i1 - 1) / HP_PAGES + 1, 0, 0) ? GMEM_EIO : r;", "return r;"),
 ("protect drops mapped bit", "return (s & ~PERM) | o->prot;", "return o->prot;"),
 ("map state drops mapped bit", "return S_MAP | o->prot;", "return o->prot;"),
 ("shared bit not recorded", "commit(o, S_SHR);", "commit(o, 0);"),
 ("shared exec mprotect skipped", "if (!is_err(r) && (o->prot & GMEM_PROT_EXEC)) r =", "if (0) r ="),
 ("sync run merges different prots", "(h == hb || u != rp)", "(h == hb)"),
 ("release run merges gaps", "if (rn && h == rs + rn) {", "if (rn) {"),
 ("release wrong length", "long r = reserve(haddr(run), (h - run) * GMEM_HOST_PAGE);", "long r = reserve(haddr(run), GMEM_HOST_PAGE);"),
 ("check accepts any bit", "if ((s & access) != access) return GMEM_EACCES;", "if (access && !(s & access)) return GMEM_EACCES;"),
 ("query shows prot of unmapped", "return (s & S_MAP) ? (long)(s & PERM) : GMEM_ENOMEM;", "return (long)(s & PERM);"),
 ("pread not clamped", "chunk = len - n > (1UL << 30) ? (1L << 30) : (long)(len - n);", "chunk = (long)(len - n);"),
 ("shared EOF check deleted", "if ((uint64_t)off + len - GMEM_HOST_PAGE >= st[12]) return GMEM_EINVAL;", ""),
 ("shared fstat error ignored", "if (is_err(r)) return r;\n\tif ((uint64_t)off", "if ((uint64_t)off"),
 ("failed copy leaves pages resident", "if (release_empty(h0, h1)) lost = 1;", ""),
 ("no icache after copy", "if (!anon && (o->prot & GMEM_PROT_EXEC)) icache_inval(a, len);", ""),
 ("no icache after protect", "if (prot & GMEM_PROT_EXEC) icache_inval(addr, len);", ""),
 ("shared failure keeps mapping", "if (is_err(r)) return release(h0, hn) ? GMEM_EIO : r;", "if (is_err(r)) return r;"),
 ("shared failure ignores error", "if (is_err(r)) return release(h0, hn) ? GMEM_EIO : r;", "if (is_err(r)) return release(h0, hn) ? GMEM_EIO : 0;"),
 ("map shared X without drop", "o->prot & ~GMEM_PROT_EXEC, MAP_FIXED", "o->prot, MAP_FIXED"),
]

# threads (counts, the table lock, unmap under a pin): (name, old, new, the GMEM_TEST that must fail, 5 runs of 5)
T = [
 ("no refcount", "if (--g_ref[h]) continue;", "--g_ref[h];", "raise_count"),
 ("no lock in gmem_host_sync", "lock();\n\tlong r = span_check(addr, len);\n\tif (!r) {\n\t\tuint64_t h0 = hindex(addr), h1 = hindex(addr + len - 1);\n\t\tr = use_union ? raise_locked(h0, h1) : lower_locked(h0, h1);\n\t}\n\tunlock();",
  "long r = span_check(addr, len);\n\tif (!r) {\n\t\tuint64_t h0 = hindex(addr), h1 = hindex(addr + len - 1);\n\t\tr = use_union ? raise_locked(h0, h1) : lower_locked(h0, h1);\n\t}", "stress"),
 ("no lock owner check", "if (seen == me) DIE(\"fault while holding the table lock\");", "", "die"),
 ("pending bit ignored", "if (g_pend[h]) { changed(h, h); r = finish_pending(h);", "if (0) { r = finish_pending(h);", "pinned"),
 ("no zeroing at the last lower", "zero_unmapped(h, 0);\n\t}\n\tg_pend[h] = 0;", "}\n\tg_pend[h] = 0;", "pinned"),
 ("no zeroing at remap", "zero_unmapped(h, 0);\n\t\t}\n\t}\n\tr = 0;", "}\n\t}\n\tr = 0;", "pinned"),
 ("partial unmap not marked pending", "if (g_ref[h]) { g_pend[h] = 1; nw = hprot(h, &o); }", "", "pinned"),
 ("copy rollback without the release helper", "{ if (release(rs, rn)) err = GMEM_EIO; rn = 0; }", "{ reserve(haddr(rs), rn * GMEM_HOST_PAGE); rn = 0; }", "pending_fail"),
 ("shared rollback without the release helper", "if (is_err(r)) return release(h0, hn) ? GMEM_EIO : r;", "if (is_err(r)) { reserve(a, len); return r; }", "replace"),
 ("pending bit kept after shared replacement", "for (uint64_t h = h0; h < h0 + hn; h++) g_pend[h] = 0;\n", "\n", "replace"),
 ("failed raise not undone", "if (h > h0 && lower_locked(h0, h - 1)) r = GMEM_EIO;", "", "pin_undo"),
 ("no change record", "__atomic_store_n(&GEN(h), GEN(h) + 1, __ATOMIC_RELAXED);", "(void)h;", "changes"),
 ("one change record for the window", "#define GEN(h) g_gen[h]", "#define GEN(h) g_gen[0]", "changes"),
 ("no change recorded by a lower", "if (u != inter) { changed(h, h);", "if (u != inter) {", "changes"),
 ("no change recorded by a raise", "if (u != hinter(h, 0)) { changed(h, h);", "if (u != hinter(h, 0)) {", "changes"),
 ("pending page keeps X", "| GMEM_PROT_READ | GMEM_PROT_WRITE) & ~GMEM_PROT_EXEC;", "| GMEM_PROT_READ | GMEM_PROT_WRITE);", "pending_x"),
 ("release of several pages ignores a later pin", "if (h < hs + hn && !g_ref[h])", "if (h < hs + hn && !g_ref[hs])", "release_pinned"),
 ("no lock in gmem_map", "lock();\n\tlong r = map_locked(addr, len, prot, flags, fd, off);\n\tunlock();", "long r = map_locked(addr, len, prot, flags, fd, off);", "map_race"),
 ("host code passed through unmap", "return err ? GMEM_EIO : 0; /*", "return err; /*", "host_errors"),
 ("host code passed through a lower", "return err ? GMEM_EIO : 0;\n}\n\nstatic long raise_locked", "return err;\n}\n\nstatic long raise_locked", "host_errors"),
 ("host code passed through strict mode", "return err ? GMEM_EIO : 0;\n}\n\nlong gmem_set_strict", "return err;\n}\n\nlong gmem_set_strict", "host_errors"),
 ("lost protect rollback not reported", "return sync_prot(o.i0 / HP_PAGES, (o.i1 - 1) / HP_PAGES + 1, 0, 0) ? GMEM_EIO : r;", "sync_prot(o.i0 / HP_PAGES, (o.i1 - 1) / HP_PAGES + 1, 0, 0); return r;", "host_errors"),
 ("lost map rollback not reported", "return lost ? GMEM_EIO : r;", "(void)lost; return r;", "host_errors"),
 ("lost shared map release not reported", "return release(h0, hn) ? GMEM_EIO : r;", "release(h0, hn); return r;", "host_errors"),
 ("stale mark ignored", "if (!g_pend[h] && !g_stale[h]) continue;", "if (!g_pend[h]) continue;", "host_errors"),
 ("stale page zeroed in place", "if (g_stale[h] && !n) {", "if (0) {", "host_errors"),
 ("uncleared page not marked", "g_stale[h] = 1; continue; }", "continue; }", "host_errors"),
 ("writable page not marked", "g_stale[h] = 1; if (!err) err = r; }", "if (!err) err = r; }", "host_errors"),
 ("stale mark cleared before the map succeeded", "zero_unmapped(h, 0);\n\t\t}\n\t}\n\tr = 0;", "zero_unmapped(h, 0);\n\t\t}\n\t\tg_stale[h] = 0;\n\t}\n\tr = 0;", "host_errors"),
 ("lost rollback not marked", "if (lost) for (uint64_t h = h0; h < h1; h++) g_stale[h] = 1;", "", "host_errors"),
 ("no lock in gmem_pin", "lock();\n\tlong r = check_locked(addr, len, access);\n\tif (!r) r = raise_locked(hindex(addr), hindex(addr + len - 1));\n\tunlock();",
  "long r = check_locked(addr, len, access);\n\tif (!r) r = raise_locked(hindex(addr), hindex(addr + len - 1));", "stress"),
 ("pin ignores the access", "long r = check_locked(addr, len, access);\n\tif (!r) r = raise_locked", "(void)access;\n\tlong r = check_locked(addr, len, 0);\n\tif (!r) r = raise_locked", "pin_access"),
 ("change recorded for the first host page only", "for (uint64_t h = h0; h <= h1; h++) __atomic_store_n", "(void)h1;\n\tfor (uint64_t h = h0; h <= h0; h++) __atomic_store_n", "changes"),
 ("partial map under a pin clears the pending mark", "\t\t\tzero_unmapped(h, 0);\n\t\t}\n\t}\n\tr = 0;", "\t\t\tzero_unmapped(h, 0);\n\t\t\tg_pend[h] = 0;\n\t\t}\n\t}\n\tr = 0;", "pend_partial"),
 ("scratch not atomic", "long r = sys_mmap((void *)haddr(h), GMEM_HOST_PAGE, PROT_READ | PROT_WRITE, NOMAP_FLAGS, -1, 0);", "(void)reserve(haddr(h), GMEM_HOST_PAGE);\n\tlong r = sys_mmap((void *)haddr(h), GMEM_HOST_PAGE, PROT_READ | PROT_WRITE, NOMAP_FLAGS, -1, 0);", "scratch_atomic"),
 ("strict mode ignores pins", "GMEM_HOST_PAGE, hprot(h, 0));\n\t\tif (is_err(r) && !err) err = r;", "GMEM_HOST_PAGE, inter);\n\t\tif (is_err(r) && !err) err = r;", "strict_pinned"),
]

def run(srcdir, out, only=None):
    env = dict(os.environ, GMEM_DIR=srcdir, OUT=out)
    if only:
        env["GMEM_TEST"] = only
    try:
        p = subprocess.run([os.path.join(HERE, "gmem_run.sh")], env=env, capture_output=True, text=True, timeout=300)  # two builds and two runs, on a loaded machine
    except subprocess.TimeoutExpired:
        return "timeout", ""
    return p.returncode, (p.stdout + p.stderr).strip().splitlines()[-1:] 

def main():
    tmp = tempfile.mkdtemp(prefix="gmem_probes_")
    survivors = []
    try:
        d = os.path.join(tmp, "mldr"); os.makedirs(d)
        for f in [n for n in os.listdir(MLDR) if os.path.isfile(os.path.join(MLDR, n))]:
            shutil.copy(os.path.join(MLDR, f), d)
        shutil.copytree(os.path.join(MLDR, "host"), os.path.join(d, "host"))  # seam headers
        rc, _ = run(d, os.path.join(tmp, "base"))
        if rc != 0:
            print("baseline FAILED"); return 1
        for i, (name, old, new) in enumerate(M):
            n = SRC.count(old)
            if n != 1:
                print("BAD PROBE %-40s pattern occurs %d times" % (name, n)); return 2
            open(os.path.join(d, "gmem.c"), "w").write(SRC.replace(old, new))
            rc, tail = run(d, os.path.join(tmp, "m%d" % i))
            killed = rc != 0
            print("%-7s %s" % ("killed" if killed else "SURVIVED", name))
            if not killed: survivors.append(name)
        for i, (name, old, new, test) in enumerate(T):
            if SRC.count(old) != 1:
                print("BAD PROBE %-40s pattern occurs %d times" % (name, SRC.count(old))); return 2
            open(os.path.join(d, "gmem.c"), "w").write(SRC.replace(old, new))
            red = sum(run(d, os.path.join(tmp, "t%d" % i), test)[0] != 0 for _ in range(5))
            print("%-7s %-44s %s red %d/5" % ("killed" if red == 5 else "SURVIVED", name, test, red), flush=True)
            if red != 5: survivors.append(name)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    n = len(M) + len(T)
    print("%d mutants, %d killed, %d survived" % (n, n - len(survivors), len(survivors)))
    return 1 if survivors else 0

sys.exit(main())
