#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Each mutant edits one source in a scratch copy; run.sh must fail at a check (exit 4), not at the compiler. Python -I, about 15 s each.
# Env as run.sh (PPC_OUT, PPC_PREFIX, ...); the scratch copies are passed through SRC_DIR, PPCG_HOST_SRC and PPCG_MLDR_DIR.

import os, shutil, subprocess, sys, tempfile

# Printed at the end: mutants that are equivalent or not observable, so "all caught" is not read as "all behaviour pinned".
UNPROBED = [
    "mmap length 0, munmap or mprotect at an unaligned address accepted by the harness: gmem refuses the same inputs with the same EINVAL (equivalent; the guests pin the results)",
    "libsystem nanosleep bge: nsec >= 1e9 reaches select with usec >= 1e6, which the host rejects with the same EINVAL (equivalent)",
    "g_fds left set after close: the host fd is closed, so every later use fails with the same EBADF (equivalent, assumes the harness opens no fd itself)",
    "a 4K page not mapped inside a populated 16K host page stays reachable by guest loads and stores (gmem limit by design, see GMEM.md); only syscalls check the table",
    "host_fd `fd < sizeof g_fds` as `<=`: fd 256 reads the byte after the table; UNTESTED (the layout of the next static is not pinned)",
    "rebase ADD_ADDR_IMM_SCALED (0x40) scaling: this ld64 never emits it for ppc, so no ppc test reaches it; UNTESTED here (tests/mldr/macos/binder_run.sh covers the shared code for 64-bit)",
]

HERE = os.path.dirname(os.path.abspath(__file__))
MLDR = os.path.join(HERE, "..", "..", "..", "..", "src", "startup", "mldr", "macos")
FILES = {"host": os.path.join(HERE, "ppcg_host.c"), "asm": os.path.join(HERE, "libsystem_ppc.s"),
         "binder": os.path.join(MLDR, "binder.c"), "mapper": os.path.join(MLDR, "macho_map.c"),
         "fatwalk": os.path.join(MLDR, "..", "fat_slice.c")}  # macho_map.c includes it; the scratch copy beside macho_map.c wins the quoted include
# (name, file key, old, new); old must occur exactly once
M = [
 ("libsystem: write number wrong", "asm", "STUB write, 4\n", "STUB write, 20\n"),
 ("libsystem: read number wrong", "asm", "STUB read, 3\n", "STUB read, 20\n"),
 ("libsystem: carry (CR0.SO) ignored", "asm", "\tsc\n\tb Lseterr\n\tblr\n\t.endmacro", "\tsc\n\tblr\n\tblr\n\t.endmacro"),
 ("libsystem: errno not stored", "asm", "\tstw r3, 0(r11)\n", "\tstw r0, 0(r11)\n"),
 ("libsystem: failure returns 0, not -1", "asm", "\tli r3, -1\n\tli r4, -1\n\tblr\n\n; int *__error", "\tli r3, 0\n\tli r4, 0\n\tblr\n\n; int *__error"),
 ("libsystem: link register clobbered by the error tail", "asm", "\tmflr r12\n\tbcl 20, 31, Lpb1\nLpb1:\n\tmflr r11\n\tmtlr r12\n", "\tbcl 20, 31, Lpb1\nLpb1:\n\tmflr r11\n"),
 ("libsystem: nanosleep select number wrong", "asm", "\tli r0, 93\n", "\tli r0, 999\n"),
 ("libsystem: nanosleep drops nsec", "asm", "\tdivwu r5, r5, r6\n", "\tli r5, 0\n"),
 ("libsystem: __error returns the cell, not errno", "asm", "\tlwz r3, lo16(Ltab+12-Lpb2)(r3)\n\tblr", "\taddi r3, r3, lo16(Ltab+12-Lpb2)\n\tblr"),
 ("harness: error does not set CR0.SO", "host", "\tcpu->cr |= CR0_SO;\n", "\tcpu->cr &= ~CR0_SO;\n"),
 ("harness: errno not returned in r3", "host", "\tcpu->gpr[3] = (uint32_t)err;\n", "\tcpu->gpr[3] = 0;\n"),
 ("harness: success leaves CR0.SO set", "host", "\tcpu->cr &= ~CR0_SO;\n\tcpu->pc += 4;\n", "\tcpu->pc += 4;\n"),
 ("harness: success does not skip the next instruction", "host", "\tcpu->cr &= ~CR0_SO;\n\tcpu->pc += 4;\n", "\tcpu->cr &= ~CR0_SO;\n"),
 ("harness: exit status from the wrong register", "host", "if (a0 > 255 || a0 == 70) die", "if (a1 > 255 || a0 == 70) die"),
 ("harness: exit 70 allowed", "host", "a0 > 255 || a0 == 70", "a0 > 255"),
 ("harness: write without a page check", "host", "guest_ok(a1, a2, GMEM_PROT_READ) ? write(", "true ? write("),
 ("harness: read without a page check", "host", "guest_ok(a1, a2, GMEM_PROT_WRITE) ? read(", "true ? read("),
 ("harness: every fd reachable", "host", "fd < sizeof g_fds && g_fds[fd]", "fd < sizeof g_fds"),
 ("harness: lseek ignores whence", "host", "(int)a3);\n\t\tif (r < 0)", "0);\n\t\tif (r < 0)"),
 ("harness: lseek offset halves swapped", "host", "(((uint64_t)a1 << 32) | a2)", "(((uint64_t)a2 << 32) | a1)"),
 ("harness: lseek result high word not returned", "host", "return succeed(cpu, (uint32_t)((uint64_t)r >> 32));", "return succeed(cpu, 0);"),
 ("harness: lseek result low word not returned", "host", "\t\tcpu->gpr[4] = (uint32_t)((uint64_t)r);\n", ""),
 ("harness: W+X mmap allowed", "host", "\tif ((prot & 2) && (prot & 4)) return EACCES;\n", ""),
 ("harness: mmap flags unchecked", "host", "(flags & ~(kinds | MAP_FIXED_ | MAP_ANON_)) || ", ""),
 ("harness: mmap area never advances", "host", "\tg_mmap_next = (uint32_t)(at + rlen);\n", ""),
 ("harness: mmap of an fd the guest did not open", "host", "(hfd = host_fd((uint32_t)fd, 0)) < 0", "(hfd = (int)fd) < 0"),
 ("harness: window check dropped", "host", "if (g >= WINDOW_SIZE || len > WINDOW_SIZE - g) die(", "if (0) die("),
 ("harness: mprotect length not rounded", "host", "\t\tuint64_t plen = ((uint64_t)a1 + GMEM_PAGE - 1) & ~(GMEM_PAGE - 1);\n\t\tif ((a2 & ~7u)", "\t\tuint64_t plen = a1;\n\t\tif ((a2 & ~7u)"),
 ("harness: --alarm accepts 0", "host", "|| v == 0 || v > 3600", "|| v > 3600"),
 ("harness: dependency check accepts any name", "host", '|| !g_libsystem) die("no mapping', '&& 0) die("no mapping'),
 ("harness: argc off by one in the start vector", "host", "put32(v + 4 * k++, (uint32_t)nav);", "put32(v + 4 * k++, (uint32_t)nav + 1);"),
 ("harness: no apple vector", "host", "\tput32(v + 4 * k++, pv[0]);\n", "\tput32(v + 4 * k++, 0);\n"),
 ("harness: stack not 16-byte aligned", "host", "uint32_t sp = (top & ~15u)", "uint32_t sp = (top & ~3u)"),
 ("binder: rebase skipped for the ppc row", "binder", "if (img->rebase_size) rebase(img);", "if (img->rebase_size && !img->arch->big_endian) rebase(img);"),
 ("binder: ignores the guest window base", "binder", "(uint8_t *)(img->host_base + s->vmaddr + off)", "(uint8_t *)(s->vmaddr + off)"),
 ("binder: slots written little-endian", "binder", "p[img->arch->big_endian ? n - 1 - i : i] = (uint8_t)v;", "p[img->arch->big_endian ? i : n - 1 - i] = (uint8_t)v;"),
 ("binder: slot read with the wrong width", "binder", "return rd_n(lib, nl + 8, psize(lib)) + lib->slide;", "return rd_n(lib, nl + 8, 8) + lib->slide;"),
 ("binder: nlist stride of 64-bit symbols", "binder", "const uint64_t esz = psize(lib) == 8 ? 16 : 12;", "const uint64_t esz = 16;"),
 ("binder: failure exits 1, not the harness status", "binder", "sys_exit(macho_die_status);\n\t__builtin_unreachable();", "sys_exit(1);\n\t__builtin_unreachable();"),
 ("harness: environ not copied into the start vector", "host", "\tfor (char **e = environ; *e && nev < 256; e++) PUT(ev[nev++], *e);", ""),
 ("harness: mmap offset from r9:r8", "host", "(int64_t)(((uint64_t)cpu->gpr[8] << 32) | cpu->gpr[9])", "(int64_t)(((uint64_t)cpu->gpr[9] << 32) | cpu->gpr[8])"),
 ("harness: write may use fd 0", "host", "if ((fd = host_fd(a0, 6)) < 0) return fail(cpu, EBADF);\n\t\tn = !a2 ? 0 : guest_ok(a1, a2, GMEM_PROT_READ)", "if ((fd = host_fd(a0, 7)) < 0) return fail(cpu, EBADF);\n\t\tn = !a2 ? 0 : guest_ok(a1, a2, GMEM_PROT_READ)"),
 ("harness: read may use fd 1", "host", "if ((fd = host_fd(a0, 1)) < 0) return fail(cpu, EBADF);", "if ((fd = host_fd(a0, 3)) < 0) return fail(cpu, EBADF);"),
 ("harness: open path bytes unchecked", "host", "\t\tif (!guest_ok((uint64_t)g + i, 1, GMEM_PROT_READ)) return EFAULT;\n", ""),
 ("harness: select timeout pointer unchecked", "host", "\t\tif (!guest_ok(a4, 8, GMEM_PROT_READ)) return fail(cpu, EFAULT);\n", ""),
 ("harness: select drops tv_usec", "host", "(suseconds_t)(int32_t)be32(tvw + 4)", "0"),
 ("binder: read-only segments stay writable", "binder", "if (!s->mapped || !(s->flags & SG_READ_ONLY)", "if (!s->mapped || 1"),
 ("binder: ppc may carry i386 text relocations", "binder", "&& img->arch->guest_mem && !img->arch->big_endian;", "&& img->arch->guest_mem;"),
 ("binder: 4-byte rebase without the slide", "binder", "uint64_t v = rd_n(img, where, 4) + slide;", "uint64_t v = rd_n(img, where, 4);"),
 ("binder: rebase type not checked", "binder", '\t\tif (type != 1 && !text) die_kind("rebase", "type is not pointer");\n', ""),
 ("binder: rebase run one slot too long", "binder", "case 0x50: n = imm; break;", "case 0x50: n = imm + 1; break;"),
 ("binder: rebase skip dropped", "binder", 'case 0x70: skip = uleb(&p, end, "rebase"); break;', 'case 0x70: uleb(&p, end, "rebase"); break;'),
 ("binder: bind skip scale", "binder", "case 0xb0: skip = (uint64_t)imm * psize(img); break;", "case 0xb0: skip = (uint64_t)imm * 8; break;"),
 ("binder: bind run count and skip swapped", "binder", 'case 0xc0: n = uleb(&p, end, "bind"); skip = uleb(&p, end, "bind"); break;', 'case 0xc0: skip = uleb(&p, end, "bind"); n = uleb(&p, end, "bind"); break;'),
 ("binder: a bind stream may end mid-state", "binder", '\t\tif (p >= end && img->arch->end_is_done && acted) return;\n\t\tif (p >= end) die_kind("bind"', '\t\tif (p >= end && img->arch->end_is_done) return;\n\t\tif (p >= end) die_kind("bind"'),
 ("binder: a rebase stream may end mid-state", "binder", "|| (img->arch->end_is_done && !acted))) die_kind(\"rebase\"", ")) die_kind(\"rebase\""),
 ("mapper: segment flags read little-endian", "mapper", "s->flags = f32(p + 52);", "s->flags = rd32(p + 52, 0);"),
 ("mapper: LC_UNIXTHREAD size guard dropped", "mapper", "if (c.cmdsize < 16 + 4 * arch->thread_count || f32(p + 8)", "if (f32(p + 8)"),
 ("mapper: byte order of the image ignored", "mapper", "g_be = arch->big_endian;", "g_be = 0;"),
 ("mapper: symbol table offset read little-endian", "mapper", "img->symoff = f32(p + 8);", "img->symoff = rd32(p + 8, 0);"),
 ("mapper: bind info offset read little-endian", "mapper", "img->bind_off = f32(p + 16);", "img->bind_off = rd32(p + 16, 0);"),
 ("mapper: thread state pc word index", "mapper", '"ppc", 18u, 1 /* PPC_THREAD_STATE */, 40, 0, 0x1000ull,', '"ppc", 18u, 1 /* PPC_THREAD_STATE */, 40, 1, 0x1000ull,'),
 ("mapper: end of stream is not an end (ppc row)", "mapper", "\t0xfeedfaceu, 1, 1, 1,\n};", "\t0xfeedfaceu, 1, 1, 0,\n};"),
 ("mapper: cputype not checked", "mapper", "if (mh.magic != arch->magic || mh.cputype != arch->cputype)", "if (mh.magic != arch->magic)"),
 ("mapper: fat row cputype ignored", "fatwalk", "if (rd32(row, big) != cputype)\n\t\t\tcontinue;\n", ""),
]

def run(edits, out):
    src = {k: open(p).read() for k, p in FILES.items()}
    for key, old, new in edits:
        src[key] = src[key].replace(old, new)
    d = os.path.join(out, "src")
    shutil.copytree(MLDR, os.path.join(d, "mldr"), ignore=lambda d, names: [n for n in names if os.path.isdir(os.path.join(d, n))])
    shutil.copytree(HERE, os.path.join(d, "ppcguest"), ignore=shutil.ignore_patterns("__pycache__"))
    paths = {"host": os.path.join(d, "ppcguest", "ppcg_host.c"), "asm": os.path.join(d, "ppcguest", "libsystem_ppc.s"),
             "binder": os.path.join(d, "mldr", "binder.c"), "mapper": os.path.join(d, "mldr", "macho_map.c"), "fatwalk": os.path.join(d, "mldr", "fat_slice.c")}
    for k, p in paths.items():
        open(p, "w").write(src[k])
    env = dict(os.environ, OUT=os.path.join(out, "run"), SRC_DIR=os.path.join(d, "ppcguest"), PPCG_HOST_SRC=paths["host"], PPCG_MLDR_DIR=os.path.join(d, "mldr"))
    try:
        p = subprocess.run([os.path.join(HERE, "run.sh")], env=env, capture_output=True, text=True, timeout=900)
    except subprocess.TimeoutExpired:
        return "timeout", ""
    return p.returncode, "\n".join((p.stdout + p.stderr).strip().splitlines())

def main():
    texts = {k: open(p).read() for k, p in FILES.items()}
    tmp = tempfile.mkdtemp(prefix="ppcguest_probes_")
    survivors, bad = [], []
    try:
        rc, tail = run([], os.path.join(tmp, "base"))
        if rc != 0:
            print("baseline FAILED", tail); return 1
        for i, (name, key, old, new) in enumerate(M):
            n = texts[key].count(old)
            if n != 1:
                print("BAD PROBE %-52s pattern occurs %d times" % (name, n)); return 2
            rc, tail = run([(key, old, new)], os.path.join(tmp, "m%d" % i))
            caught = rc == 4 and "\nFAIL:" in "\n" + tail
            tail = next((l for l in reversed(tail.splitlines()) if l.startswith("FAIL:")), tail.splitlines()[-1] if tail else "")
            print("%-8s %-52s %s" % ("killed" if caught else ("SURVIVED" if rc == 0 else "BAD(rc=%s)" % rc), name, tail[:110] if rc != 0 else ""), flush=True)
            if rc == 0: survivors.append(name)
            elif not caught: bad.append(name)
            shutil.rmtree(os.path.join(tmp, "m%d" % i), ignore_errors=True)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print("unprobed:", *UNPROBED, sep="\n  ")
    print("%d mutants, %d caught, %d survived, %d not caught by a check" % (len(M), len(M) - len(survivors) - len(bad), len(survivors), len(bad)))
    return 1 if survivors or bad else 0

sys.exit(main())
