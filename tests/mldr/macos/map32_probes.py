#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Mutation probes for the guest rows of src/startup/mldr/macos/macho_map.c: every mutant must fail tests/mldr/macos/map32_run.sh at a test, not
at the compiler. Run with python3 -I. Exit 1 if the baseline fails or any mutant survives."""
import os, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
MLDR = os.path.join(HERE, "..", "..", "..", "src", "startup", "mldr", "macos")
SRC = open(os.path.join(MLDR, "macho_map.c")).read()

# (name, old, new); old must occur exactly once
M = [
 ("i386 cputype is the 64-bit one", '"i386", 7u,', '"i386", 0x01000007u,'),
 ("i386 pc is word 9", "1 /* i386_THREAD_STATE */, 16, 10,", "1 /* i386_THREAD_STATE */, 16, 9,"),
 ("32-bit header is 32 bytes", "const uint32_t hsize = wide ? 32 : 28;", "const uint32_t hsize = 32;"),
 ("32-bit vmsize read at the 64-bit offset", "s->vmsize = f32(p + 28);", "s->vmsize = f32(p + 32);"),
 ("32-bit initprot read at the 64-bit offset", "s->initprot = f32(p + 44);", "s->initprot = f32(p + 60);"),
 ("window top is 8 GiB", "0x1000ull, 0x100000000ull,\n\t0xfeedfaceu, 1, 0, 0,", "0x1000ull, 0x200000000ull,\n\t0xfeedfaceu, 1, 0, 0,"),
 ("window starts at the null page", "0x1000ull, 0x100000000ull,\n\t0xfeedfaceu, 1, 0, 0,", "0x0ull, 0x100000000ull,\n\t0xfeedfaceu, 1, 0, 0,"),
 ("page is 16K for i386", '"i386", 7u, 1 /* i386_THREAD_STATE */, 16, 10, 0x1000ull,', '"i386", 7u, 1 /* i386_THREAD_STATE */, 16, 10, 0x4000ull,'),
 ("x86_64-fex pc is word 15", "4 /* x86_THREAD_STATE64 */, 42, 16, 0x1000ull,\n\t0x100000000ull, 0x1000000000ull,", "4 /* x86_THREAD_STATE64 */, 42, 15, 0x1000ull,\n\t0x100000000ull, 0x1000000000ull,"),
 ("no zero tail", "for (uint64_t k = 0, zn = page - (s->filesize & (page - 1)); k < zn; k++) z[k] = 0;", "(void)z;"),
 ("tail never made read-only", "if (!(hp & GMEM_PROT_WRITE) && gmem_protect(base + vmaddr, file_end - vmaddr, hp) < 0) macho_die(\"mprotect failed\");", ""),
 ("X reaches gmem", "unsigned hp = ((unsigned)prot & ~(unsigned)PROT_EXEC) | (prot & PROT_EXEC ? GMEM_PROT_READ : 0);", "unsigned hp = (unsigned)prot;"),
 ("no bss mapping", "if (vm_end > file_end) {", "if (0) {"),
 ("execute-only segment unreadable", "| (prot & PROT_EXEC ? GMEM_PROT_READ : 0)", ""),
 ("no zero tail when vmsize == filesize", "int tail = s->filesize & (page - 1);", "int tail = s->vmsize > s->filesize && (s->filesize & (page - 1));"),
 ("window top excluded", "hi > arch->guest_hi ||", "hi >= arch->guest_hi ||"),
 ("thread command size unchecked", "c.cmdsize < 16 + 4 * arch->thread_count ||", ""),
 ("fat slice offset ignored", "(long)(slice_off + s->fileoff));", "(long)(s->fileoff + (slice_off & 0)));"),
 ("one-architecture guard removed", 'if (used_arch && used_arch != arch) macho_die("one process maps one architecture only");', ""),
 ("host row accepts a base", 'if (!arch->guest_mem && host_base) macho_die("host rows map at their own addresses");', ""),
 ("magic not compared", "if (mh.magic != arch->magic || mh.cputype != arch->cputype)", "if (mh.cputype != arch->cputype)"),
 ("slide start not 1 GiB aligned", "reloc_next = (arch->guest_lo + (arch->guest_hi - arch->guest_lo) / 2) & ~0x3fffffffull;", "reloc_next = arch->guest_lo + (arch->guest_hi - arch->guest_lo) / 2;"),
 ("32-bit segment width check dropped", "if (cmdsize < (wide ? 72u : 56u)) return 0;", "if (cmdsize < 24u) return 0;"),
 ("host base not added to file pointers", "(img->host_base + s->vmaddr + (off - s->fileoff))", "(s->vmaddr + (off - s->fileoff))"),
 ("guest rows reserve host memory", "if (!arch->guest_mem) {\n\t\tlong r = sys_mmap((void *)lo", "if (1) {\n\t\tlong r = sys_mmap((void *)lo"),
]

def run(srcdir, out):
    env = dict(os.environ, MACHO_MAP_DIR=srcdir, OUT=out)
    try:
        p = subprocess.run([os.path.join(HERE, "map32_run.sh")], env=env, capture_output=True, text=True, timeout=300)
    except subprocess.TimeoutExpired:
        return "timeout", ""
    return p.returncode, "\n".join((p.stdout + p.stderr).strip().splitlines()[-3:])

def main():
    tmp = tempfile.mkdtemp(prefix="map32_probes_")
    survivors = []
    try:
        d = os.path.join(tmp, "mldr"); os.makedirs(d)
        for f in [n for n in os.listdir(MLDR) if os.path.isfile(os.path.join(MLDR, n))]:
            shutil.copy(os.path.join(MLDR, f), d)
        shutil.copytree(os.path.join(MLDR, "host"), os.path.join(d, "host"))  # seam headers
        rc, tail = run(d, os.path.join(tmp, "base"))
        if rc != 0:
            print("baseline FAILED", tail); return 1
        for i, (name, old, new) in enumerate(M):
            n = SRC.count(old)
            if n != 1:
                print("BAD PROBE %-44s pattern occurs %d times" % (name, n)); return 2
            open(os.path.join(d, "macho_map.c"), "w").write(SRC.replace(old, new))
            rc, tail = run(d, os.path.join(tmp, "m%d" % i))
            if ": error:" in tail or "error generated" in tail or "errors generated" in tail:
                print("BAD PROBE %-44s does not compile: %s" % (name, tail)); return 2
            killed = rc != 0
            crash = any(w in tail for w in ("Bus error", "Segmentation", "Abort trap"))
            print("%-8s %-44s %s" % (("killed*" if crash else "killed") if killed else "SURVIVED", name, tail.splitlines()[-1] if killed else ""))
            if not killed: survivors.append(name)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print("%d mutants, %d killed, %d survived" % (len(M), len(M) - len(survivors), len(survivors)))
    return 1 if survivors else 0

sys.exit(main())
