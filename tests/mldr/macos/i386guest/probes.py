#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Each mutant edits one source in a scratch copy; run.sh must fail at a check (exit 4), not at the compiler. About 10 s each.
import os, shutil, subprocess, sys, tempfile

# Printed at the end: mutants that are equivalent or not observable, so "all caught" is not read as "all behaviour pinned".
UNPROBED = [
    "libsystem nanosleep without the nsec check: the host's select rejects any usec >= 1000000 with the same EINVAL",
    "libsystem nanosleep jae vs ja: nsec == 1e9 reaches select with usec 1000000, which the host rejects with the same EINVAL",
    "mmap fd sign extension and the offset's high word: the guests map with fd -1 or offset 0, and a4 is cast to int32 anyway",
    "select tv length 8 vs 16 bytes: the guest's tv sits in readable stack either way",
]

HERE = os.path.dirname(os.path.abspath(__file__))
FEXD = os.path.join(HERE, "..", "..", "..", "..", "src", "startup", "mldr", "emu", "fex", "macos")
MLDR = os.path.join(HERE, "..", "..", "..", "..", "src", "startup", "mldr", "macos")
LIBSYS = os.path.join(HERE, "..", "..", "..", "..", "src", "startup", "mldr", "macos", "libsystem")
FILES = {"host": os.path.join(FEXD, "fex_host.cpp"), "asm": os.path.join(LIBSYS, "libsystem_i386.s"),
         "binder": os.path.join(MLDR, "binder.c")}
# (name, file key, old, new); old must occur exactly once
M = [
 ("libsystem: write number wrong", "asm", "STUB write, 4\n", "STUB write, 20\n"),
 ("libsystem: carry ignored", "asm", "\tint $0x80\n\tjc Lseterr\n\tret\n.endm", "\tint $0x80\n\tret\n.endm"),
 ("libsystem: errno not stored", "asm", "movl %eax, Lerrno-Lpc(%ecx)", "movl $0, Lerrno-Lpc(%ecx)"),
 ("libsystem: __error returns another slot", "asm", "leal Lerrno-Lpc2(%eax), %eax", "leal Lerrno-Lpc2+4(%eax), %eax"),
 ("libsystem: edx not set on error", "asm", "\tmovl $-1, %edx\n", ""),
 ("libsystem: mmap number wrong", "asm", "STUB mmap, 197", "STUB mmap, 198"),
 ("libsystem: lseek number wrong", "asm", "STUB lseek, 199", "STUB lseek, 200"),
 ("libsystem: nanosleep select number wrong", "asm", "movl $93, %eax", "movl $999, %eax"),
 ("libsystem: nanosleep drops nsec", "asm", "\tdivl (%esp)\n", "\txorl %eax, %eax\n"),
 ("libsystem: nanosleep leaves a word on the stack", "asm", "leal 36(%esp), %esp", "leal 32(%esp), %esp"),
 ("binder: 32-bit bind writes 8 bytes", "binder", "wr_n(img, where, v, psize(img));", "wr_n(img, where, v, 8);"),
 ("binder: nlist stride is 16", "binder", "psize(lib) == 8 ? 16 : 12;", "16;"),
 ("binder: nlist value read as 8 bytes", "binder", "rd_n(lib, nl + 8, psize(lib))", "rd_n(lib, nl + 8, 8)"),
 ("binder: rebase skipped for the i386 row", "binder", "if (img->rebase_size) rebase(img);", "if (img->rebase_size && psize(img) == 8) rebase(img);"),
 ("binder: text relocations skipped", "binder", "else rebase32(img, where, img->slide);", "else if (!text) rebase32(img, where, img->slide);"),
 ("binder: text segment stays writable", "binder", "if ((opened >> i & 1) && seg_protect(", "if (0 && (opened >> i & 1) && seg_protect("),
 ("binder: 32-bit overflow not checked on rebase", "binder", '\tif (v >> 32) die_kind("rebase", "rebased pointer does not fit 32 bits");\n', ""),
 ("binder: rebase DONE optional at any i386 length", "binder", "psize(img) == 8 || img->rebase_size % 4 ||", "psize(img) == 8 ||"),
 ("binder: bind DONE optional", "binder", 'if (p >= end) die_kind("bind", "opcode stream ends without DONE");', "if (p >= end) return;"),
 ("binder: rebase scaled skip uses 8-byte slots", "binder", "case 0x40: off += (uint64_t)imm * psize(img);", "case 0x40: off += (uint64_t)imm * 8;"),
 ("binder: bind scaled skip uses 8-byte slots", "binder", "case 0xb0: skip = (uint64_t)imm * psize(img); break;", "case 0xb0: skip = (uint64_t)imm * 8; break;"),
 ("binder: stride assumes 8-byte slots", "binder", "__builtin_add_overflow(skip, psize(img), &step)", "__builtin_add_overflow(skip, 8, &step)"),
 ("binder: 4-byte alignment not checked", "binder", '(off & (w - 1))) die_kind(kind, w == 8 ? "target not 8-byte aligned" : "target not 4-byte aligned");', "(off & (w - 1))) (void)0;"),
 ("binder: slot size check relaxed to one byte", "binder", "s->vmsize - off < w", "s->vmsize - off < 1"),
 ("binder: bound address above 32 bits not refused", "binder", '\tif (psize(img) == 4 && v >> 32) die_kind("bind", "bound address does not fit 32 bits");\n', ""),
 ("binder: failure exits 1, not the harness status", "binder", "sys_exit(macho_die_status);", "sys_exit(1);"),
 ("harness: error does not set CF", "host", "set_carry(err != 0);", "set_carry(false);"),
 ("harness: errno not returned in eax", "host", "s.gregs[FEXCore::X86State::REG_RAX] = static_cast<uint32_t>(err);", "s.gregs[FEXCore::X86State::REG_RAX] = 0;"),
 ("harness: lseek result high half dropped", "host", "if (nr == kSysLseek) s.gregs[FEXCore::X86State::REG_RDX] = static_cast<uint32_t>(ret >> 32);", ""),
 ("harness: lseek offset high word dropped", "host", "a[1] = static_cast<uint64_t>(w[1]) | static_cast<uint64_t>(w[2]) << 32;", "a[1] = w[1];"),
 ("harness: lseek whence from the wrong word", "host", "        a[2] = w[3];", "        a[2] = w[2];"),
 ("harness: arguments read one word too high", "host", "fetch32(esp + 4 + 4 * i, &w[i])", "fetch32(esp + 8 + 4 * i, &w[i])"),
 ("harness: i386 mmap area is the x86_64 one", "host", "g_mmap_next = g_is32 ? kMmap32Lo : kMmapLo;", "g_mmap_next = kMmapLo;"),
 ("harness: select reads a 64-bit timeval", "host", "    if (g_is32) {\n      int32_t tvw[2];", "    if (false) {\n      int32_t tvw[2];"),
 ("harness: start frame carries the wrong argv", "host", "store(g_start.sp + 8, g_start.argv);", "store(g_start.sp + 8, g_start.envp);"),
 ("harness: start frame carries no apple vector", "host", "store(g_start.sp + 16, g_start.apple);", "store(g_start.sp + 16, 0);"),
 ("harness: glue does not pass main's status", "host", "{0x50, 0x50, 0xb8,", "{0x90, 0x50, 0xb8,"),
 ("harness: unmapped stack page not checked", "host", "if (gmem_check(reinterpret_cast<uint64_t>(p), 4, GMEM_PROT_READ) != 0) return false;", ""),
]

def run(edits, out):
    src = {k: open(p).read() for k, p in FILES.items()}
    for key, old, new in edits:
        src[key] = src[key].replace(old, new)
    d = os.path.join(out, "src")
    shutil.copytree(MLDR, os.path.join(d, "mldr"), ignore=lambda d, names: [n for n in names if os.path.isdir(os.path.join(d, n))])
    shutil.copytree(LIBSYS, os.path.join(d, "libsystem"))
    paths = {"host": os.path.join(d, "fex_host.cpp"), "asm": os.path.join(d, "libsystem", "libsystem_i386.s"), "binder": os.path.join(d, "mldr", "binder.c")}
    for k, p in paths.items():
        open(p, "w").write(src[k])
    env = dict(os.environ, OUT=os.path.join(out, "run"), FEX_HOST_SRC=paths["host"], MLDR_DIR=os.path.join(d, "mldr"), LIBSYS_DIR=os.path.join(d, "libsystem"))
    try:
        p = subprocess.run([os.path.join(HERE, "run.sh")], env=env, capture_output=True, text=True, timeout=600)
    except subprocess.TimeoutExpired:
        return "timeout", ""
    return p.returncode, "\n".join((p.stdout + p.stderr).strip().splitlines())

def main():
    texts = {k: open(p).read() for k, p in FILES.items()}
    tmp = tempfile.mkdtemp(prefix="i386guest_probes_")
    survivors, bad = [], []
    try:
        rc, tail = run([], os.path.join(tmp, "base"))
        if rc != 0:
            print("baseline FAILED", tail); return 1
        for i, (name, key, old, new) in enumerate(M):
            n = texts[key].count(old)
            if n != 1:
                print("BAD PROBE %-48s pattern occurs %d times" % (name, n)); return 2
            rc, tail = run([(key, old, new)], os.path.join(tmp, "m%d" % i))
            caught = rc == 4 and "\nFAIL:" in "\n" + tail
            tail = next((l for l in reversed(tail.splitlines()) if l.startswith("FAIL:")), tail.splitlines()[-1] if tail else "")
            print("%-8s %-48s %s" % ("killed" if caught else ("SURVIVED" if rc == 0 else "BAD(rc=%s)" % rc), name, tail[:110] if rc != 0 else ""), flush=True)
            if rc == 0: survivors.append(name)
            elif not caught: bad.append(name)
            shutil.rmtree(os.path.join(tmp, "m%d" % i), ignore_errors=True)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print("unprobed:", *UNPROBED, sep="\n  ")
    print("%d mutants, %d caught, %d survived, %d not caught by a check" % (len(M), len(M) - len(survivors) - len(bad), len(survivors), len(bad)))
    return 1 if survivors or bad else 0

sys.exit(main())
