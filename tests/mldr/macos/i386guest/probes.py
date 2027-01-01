#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Each mutant edits one source in a scratch copy; run.sh must fail at a check (exit 4), not at the compiler. About 10 s each.
import os, shutil, subprocess, sys, tempfile

# Printed at the end: mutants that are equivalent or not observable, so "all caught" is not read as "all behaviour pinned".
UNPROBED = [
    "harness: pipe close(p[1]) when own_fd(p[0]) fails: it only releases a host fd the guest never sees, so no guest result differs; a test would need the harness's own fd count",
    "harness: fcntl stdio mask 0 for F_SETFL: redundant with the shares_stdio refusal, and F_SETFD on stdio changes only per-fd flags that no test reads",
    "harness: pread and pwrite stdio masks (1 and 6): reading fd 0 or writing fd 1 or 2 through them is not exercised by a guest",
    "harness: F_GETPATH out-length (strlen + 1 against the full buffer): the guest buffers are always large enough or wholly unmapped",
    "harness: kill of a nonexistent pid with a signal other than 0 is EPERM, where the kernel says ESRCH: the policy answers before the lookup; documented in PROVENANCE",
    "libsystem nanosleep without the nsec check: the host's select rejects any usec >= 1000000 with the same EINVAL",
    "libsystem nanosleep jae vs ja: nsec == 1e9 reaches select with usec 1000000, which the host rejects with the same EINVAL",
    "mmap fd sign extension and the offset's high word: the guests map with fd -1 or offset 0, and a4 is cast to int32 anyway",
    "select tv length 8 vs 16 bytes: the guest's tv sits in readable stack either way",
    "harness: st_lspare and st_qspare offsets: the host reports zero for all three, so a displaced field is not visible",
    "harness: dup2 `to < 3` clause: redundant while the harness holds the stdio fds open (the other clause refuses the same calls)",
    "libsystem getcwd: F_GETPATH carry ignored: only a failing F_GETPATH on an open directory shows it, and there is no rmdir stub to make one",
    "harness: getuid/geteuid/getgid/getegid/getppid swapped with each other: the values are equal on the test host or only range-checked",
    "harness: the hook skipped after a gmem_unmap that returned an error (gmem can fail after it unmapped): no guest can make gmem_unmap fail late; guest_sys_run's unit2 injects it",
    "harness: fex_invalidate without the unique code-invalidation lock: FEX asserts it only in debug builds, and one guest thread cannot race itself",
]

HERE = os.path.dirname(os.path.abspath(__file__))
FEXD = os.path.join(HERE, "..", "..", "..", "..", "src", "startup", "mldr", "emu", "fex", "macos")
MLDR = os.path.join(HERE, "..", "..", "..", "..", "src", "startup", "mldr", "macos")
LIBSYS = os.path.join(HERE, "..", "..", "..", "..", "src", "startup", "mldr", "macos", "libsystem")
FILES = {"host": os.path.join(FEXD, "fex_host.cpp"), "asm": os.path.join(LIBSYS, "libsystem_i386.s"),
         "binder": os.path.join(MLDR, "binder.c"), "gsys": os.path.join(MLDR, "guest_sys.c")}

def _nums():
    out = []
    for name, num in [("read", 3), ("open", 5), ("openat", 463), ("close", 6), ("unlink", 10), ("chdir", 12), ("getpid", 20), ("getuid", 24),
                      ("geteuid", 25), ("access", 33), ("getppid", 39), ("dup", 41), ("getegid", 43), ("getgid", 47), ("ioctl", 54),
                      ("munmap", 73), ("mprotect", 74), ("dup2", 90), ("fcntl", 92), ("pread", 153), ("pwrite", 154), ("stat", 338),
                      ("fstat", 339), ("lstat", 340)]:
        out.append(("libsystem: %s number wrong" % name, "asm", "STUB %s, %d" % (name, num), "STUB %s, 999" % name))
    return out

def _st32():
    out = []
    for name, off in [("Dev", 0), ("Mode", 4), ("Nlink", 6), ("Ino", 8), ("Uid", 16), ("Gid", 20), ("Rdev", 24), ("Atime", 28), ("Mtime", 36),
                      ("Ctime", 44), ("Btime", 52), ("Size64", 60), ("Blocks", 68), ("Blksize", 76), ("Flags", 80), ("Gen", 84)]:
        old = "kSt32%s = %d" % (name, off)
        out.append(("harness: stat field %s displaced" % name, "host", old, "kSt32%s = %d" % (name, off + 4 if name != "Gen" else off - 4)))
    return out
# (name, file key, old, new); old must occur exactly once
M = _nums() + _st32() + [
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
 ("libsystem: kill POSIX word 0", "asm", "_kill:\n\tpushl $1\n", "_kill:\n\tpushl $0\n"),
 ("libsystem: kill number wrong", "asm", "movl $37, %eax", "movl $999, %eax"),
 ("libsystem: kill frame leaves a word", "asm", "movl $37, %eax\n\tint $0x80\n\tleal 16(%esp), %esp", "movl $37, %eax\n\tint $0x80\n\tleal 12(%esp), %esp"),
 ("libsystem: gettimeofday third word 1", "asm", "_gettimeofday:\n\tpushl $0\n", "_gettimeofday:\n\tpushl $1\n"),
 ("libsystem: gettimeofday number wrong", "asm", "movl $116, %eax", "movl $999, %eax"),
 ("libsystem: gettimeofday passes tv twice", "asm", "\tpushl 12(%esp)       // tz\n\tpushl 12(%esp)       // tv\n", "\tpushl 12(%esp)       // tz\n\tpushl 8(%esp)        // tv\n"),
 ("libsystem: pipe number wrong", "asm", "movl $42, %eax", "movl $999, %eax"),
 ("libsystem: pipe second fd taken from eax", "asm", "\tmovl %eax, (%ecx)\n\tmovl %edx, 4(%ecx)\n\txorl %eax, %eax", "\tmovl %eax, (%ecx)\n\tmovl %eax, 4(%ecx)\n\txorl %eax, %eax"),
 ("libsystem: pipe returns the first fd", "asm", "\tmovl %edx, 4(%ecx)\n\txorl %eax, %eax\n", "\tmovl %edx, 4(%ecx)\n"),
 ("libsystem: getcwd NULL buffer accepted", "asm", "\ttestl %ebx, %ebx\n\tjz Lgetcwd_inval\n", ""),
 ("libsystem: getcwd size 0 accepted", "asm", "\ttestl %esi, %esi\n\tjz Lgetcwd_inval\n", ""),
 ("libsystem: getcwd open number wrong", "asm", "movl $5, %eax\n\tint $0x80\n\tleal 16(%esp), %esp\n\tjc Lgetcwd_fail", "movl $999, %eax\n\tint $0x80\n\tleal 16(%esp), %esp\n\tjc Lgetcwd_fail"),
 ("libsystem: getcwd F_GETPATH command wrong", "asm", "pushl $50\n", "pushl $9999\n"),
 ("libsystem: getcwd does not close", "asm", "movl $6, %eax\n\tint $0x80\n\tleal 8(%esp), %esp", "movl $999, %eax\n\tint $0x80\n\tleal 8(%esp), %esp"),
 ("libsystem: getcwd size boundary", "asm", "ja Lgetcwd_range", "jae Lgetcwd_range"),
 ("libsystem: getcwd ERANGE errno", "asm", "movl $34, %eax", "movl $12, %eax"),
 ("libsystem: getcwd copies nothing", "asm", "movb %al, (%ebx,%edx)", "nop"),
 ("libsystem: getcwd EINVAL errno", "asm", "Lgetcwd_inval:\n\tmovl $22, %eax", "Lgetcwd_inval:\n\tmovl $12, %eax"),
 ("libsystem: getcwd leaves its frame", "asm", "addl $1028, %esp", "addl $1024, %esp"),
 ("binder: i386 bind stream end accepted after any action", "binder", "(psize(img) == 4 && img->bind_size % 4 == 0)", "psize(img) == 4"),
 ("binder: i386 bind stream end never accepted", "binder", "(psize(img) == 4 && img->bind_size % 4 == 0)", "0"),
 ("harness: kill signals any pid", "gsys", "\tif (sig != 0 && pid != getpid()) return EPERM;\n", ""),
 ("harness: kill ignores the POSIX flag", "gsys", "if (posix != 1) {", "if ((void)posix, 0) {"),
 ("harness: kill reads two words", "host", "case kSysRead: case kSysWrite: case kSysOpen: case kSysMprotect: case kSysKill: case kSysIoctl:", "case kSysRead: case kSysWrite: case kSysOpen: case kSysMprotect: case kSysIoctl:"),
 ("harness: dup2 replaces any host fd", "gsys", " || (!gs->fds[to] && fcntl((int)to, F_GETFD) != -1)", ""),
 ("harness: any ioctl forwarded", "gsys", "if (cmd != GS_FIONREAD && cmd != GS_FIONBIO && cmd != GS_FIOCLEX && cmd != GS_FIONCLEX &&\n\t    cmd != GS_TIOCGWINSZ && cmd != GS_TIOCGETA_32 && cmd != GS_TIOCGETA_64) {", "if (0) {"),
 ("harness: any fcntl command forwarded", "gsys", "if (cmd != F_DUPFD && cmd != F_DUPFD_CLOEXEC && cmd != F_GETFD && cmd != F_SETFD && cmd != F_GETFL && cmd != F_SETFL && cmd != F_GETPATH) {", "if (0) {"),
 ("harness: gettimeofday third argument not written", "host", "else if (a2 && !(guest_ok(a2, 8, GMEM_PROT_WRITE) && write_guest_mem(a2, &now, sizeof now))) err = EFAULT;", ""),
 ("commpage: counter scale ignored", "host", "freq, __builtin_ctz(tsc.ebx), now);", "freq, 0, now);"),
 ("harness: gettimeofday third argument range unchecked", "host", "guest_ok(a2, 8, GMEM_PROT_WRITE) && ", ""),
 ("harness: gettimeofday third argument: failed write ignored", "host", "!(guest_ok(a2, 8, GMEM_PROT_WRITE) && write_guest_mem(a2, &now, sizeof now))", "(guest_ok(a2, 8, GMEM_PROT_WRITE) && write_guest_mem(a2, &now, sizeof now), false)"),
 ("harness: gettimeofday tv written without a range check", "host", "guest_ok(a0, g_is32 ? 8 : 16, GMEM_PROT_WRITE) && ", ""),
 ("harness: gettimeofday checks all three pointers first", "host", "    if (a0 && !(guest_ok(a0, g_is32 ? 8 : 16, GMEM_PROT_WRITE) && put_timeval(a0, tv))) err = EFAULT;", "    if ((a0 && !guest_ok(a0, g_is32 ? 8 : 16, GMEM_PROT_WRITE)) || (a1 && !guest_ok(a1, sizeof tz, GMEM_PROT_WRITE)) ||\n        (a2 && !guest_ok(a2, 8, GMEM_PROT_WRITE))) err = EFAULT;\n    else if (a0 && !(guest_ok(a0, g_is32 ? 8 : 16, GMEM_PROT_WRITE) && put_timeval(a0, tv))) err = EFAULT;"),
 ("harness: gettimeofday writes a part of a bad value", "host", "    if (a0 && !(guest_ok(a0, g_is32 ? 8 : 16, GMEM_PROT_WRITE) && put_timeval(a0, tv))) err = EFAULT;", "    if (a0 && guest_ok(a0, 4, GMEM_PROT_WRITE)) write_guest_mem(a0, &tv, 4);\n    if (a0 && !(guest_ok(a0, g_is32 ? 8 : 16, GMEM_PROT_WRITE) && put_timeval(a0, tv))) err = EFAULT;"),
 ("harness: refresh writes boot time 0", "host", "if (g_comm_rw) guest_commpage_refresh(g_comm_rw, &g_clock);", "if (g_comm_rw) { guest_commpage_refresh(g_comm_rw, &g_clock); memset(g_comm_rw + 0xc8, 0, 8); }"),
 ("harness: refresh writes a continuous time longer than the uptime", "host", "if (g_comm_rw) guest_commpage_refresh(g_comm_rw, &g_clock);", "if (g_comm_rw) { guest_commpage_refresh(g_comm_rw, &g_clock); memset(g_comm_rw + 0xc0, 0x7f, 8); }"),
 ("harness: stat range unchecked", "host", "  if (!guest_ok(g, sizeof b, GMEM_PROT_WRITE)) return EFAULT;\n", ""),
 ("harness: stat writes the 64-bit layout", "host", "  if (!g_is32) {\n    if (!guest_ok(g, sizeof st", "  if (true) {\n    if (!guest_ok(g, sizeof st"),
 ("harness: stat and lstat swapped", "host", "(nr == kSysStat ? stat(path, &st) : lstat(path, &st))", "(nr == kSysStat ? lstat(path, &st) : stat(path, &st))"),
 ("harness: stat timespec nsec dropped", "host", "put(off + 4, static_cast<uint32_t>(t.tv_nsec), 4);", "put(off + 4, 0, 4);"),
 ("harness: stat size is 32-bit", "host", "put(kSt32Size64, static_cast<uint64_t>(st.st_size), 8);", "put(kSt32Size64, static_cast<uint32_t>(st.st_size), 8);\n  put(kSt32Size64 + 4, 0, 4);"),
 ("harness: pread offset high word dropped", "host", "a[3] = static_cast<uint64_t>(w[3]) | static_cast<uint64_t>(w[4]) << 32;", "a[3] = w[3];"),
 ("harness: pread offset words swapped", "host", "a[3] = static_cast<uint64_t>(w[3]) | static_cast<uint64_t>(w[4]) << 32;", "a[3] = static_cast<uint64_t>(w[4]) | static_cast<uint64_t>(w[3]) << 32;"),
 ("harness: pipe second fd not returned in edx", "host", "      if (nr == kSysPipe) s.gregs[FEXCore::X86State::REG_RDX] = static_cast<uint32_t>(ret2);\n", ""),
 ("harness: pread without a page check", "host", "!guest_ok(a1, a2, rd ? GMEM_PROT_WRITE : GMEM_PROT_READ)", "false"),
 ("harness: gettimeofday writes a 64-bit timeval", "host", "  if (g_is32) {\n    const int32_t w[2] = {static_cast<int32_t>(tv.tv_sec)", "  if (false) {\n    const int32_t w[2] = {static_cast<int32_t>(tv.tv_sec)"),
 ("harness: openat directory fd not checked", "gsys", "(dirfd = guest_sys_host_fd(gs, (uint32_t)dirfd_arg, 0)) < 0", "(dirfd = (int32_t)dirfd_arg) < -9999"),
 ("harness: access mode ignored", "host", "access(path, static_cast<int>(a1))", "access(path, 0)"),
 ("harness: tz written without a range check", "host", "guest_ok(a1, sizeof tz, GMEM_PROT_WRITE) && ", ""),
 ("harness: tz: failed write ignored", "host", "!(guest_ok(a1, sizeof tz, GMEM_PROT_WRITE) && write_guest_mem(a1, tz, sizeof tz))", "(guest_ok(a1, sizeof tz, GMEM_PROT_WRITE) && write_guest_mem(a1, tz, sizeof tz), false)"),
 ("harness: dup of a stdio fd not tracked", "gsys", "\tif (!err) gs->stdio_dup[fd] = alias;\n", "\t(void)alias;\n"),
 ("harness: dup2 of a stdio fd not tracked", "gsys", "\tgs->stdio_dup[to] = alias;\n\t*ret = to;", "\t(void)alias;\n\t*ret = to;"),
 ("harness: F_DUPFD of a stdio fd not tracked", "gsys", "\t\tif (!err) gs->stdio_dup[r] = alias;\n", "\t\t(void)alias;\n"),
 ("harness: FIONBIO allowed on stdio", "gsys", " || (cmd == GS_FIONBIO && guest_sys_shares_stdio(gs, a))", ""),
 ("harness: F_SETFL allowed on stdio dups", "gsys", " || (cmd == F_SETFL && guest_sys_shares_stdio(gs, a))", ""),
 ("harness: only fd 0 to 2 count as stdio", "gsys", "return fd < 3 || (fd < sizeof gs->stdio_dup && gs->stdio_dup[fd]);", "return (void)gs, fd < 3;"),
 ("harness: stat inode high word dropped", "host", "put(kSt32Ino, st.st_ino, 8);", "put(kSt32Ino, static_cast<uint32_t>(st.st_ino), 8);"),
 ("harness: open of /dev/fd entries allowed", "gsys", "if (guest_sys_opens_dev_fd(path, AT_FDCWD, 0)) return EACCES;", "if (0) return EACCES;"),
 ("harness: openat of /dev/fd entries allowed", "gsys", "if (guest_sys_opens_dev_fd(path, dirfd, 0)) return EACCES;", "if (0) return EACCES;"),
 ("harness: /dev/fd symlinks not followed", "gsys", "\tconst ssize_t n = readlink(full, link, sizeof link - 1);", "\tconst ssize_t n = -1;"),
 ("harness: relative symlink target taken from the cwd", "gsys", 'else snprintf(tgt, sizeof tgt, "%.*s%s", dlen, full, link);', 'else snprintf(tgt, sizeof tgt, "%.*s%s", dlen * 0, full, link);'),
 ("harness: directory fd not joined to the path", "gsys", 'snprintf(full, sizeof full, "%s/%s", dir, path);', 'snprintf(full, sizeof full, "%s", path);'),
 ("harness: FIOCLEX allowed on stdio", "gsys", "cmd == GS_FIOCLEX || cmd == GS_FIONCLEX ? 0 : 7", "7"),
 ("libsystem: pipe carry ignored", "asm", "\tint $0x80\n\tjc Lseterr\n\tmovl 4(%esp), %ecx\n", "\tint $0x80\n\tmovl 4(%esp), %ecx\n"),
 ("libsystem: getcwd copies one byte too many", "asm", "\tcmpl %ecx, %edx\n\tjb 3b\n", "\tcmpl %ecx, %edx\n\tjbe 3b\n"),
 ("harness: error does not set CF", "host", "set_carry(err != 0);", "set_carry(false);"),
 ("harness: errno not returned in eax", "host", "s.gregs[FEXCore::X86State::REG_RAX] = static_cast<uint32_t>(err);", "s.gregs[FEXCore::X86State::REG_RAX] = 0;"),
 ("harness: lseek result high half dropped", "host", "if (nr == kSysLseek) s.gregs[FEXCore::X86State::REG_RDX] = static_cast<uint32_t>(ret >> 32);", ""),
 ("harness: lseek offset high word dropped", "host", "kSysLseek) { // fd, offset (two words), whence\n        a[1] = static_cast<uint64_t>(w[1]) | static_cast<uint64_t>(w[2]) << 32;", "kSysLseek) { // fd, offset (two words), whence\n        a[1] = w[1];"),
 ("harness: lseek whence from the wrong word", "host", "        a[2] = w[3];", "        a[2] = w[2];"),
 ("harness: arguments read one word too high", "host", "if (!fetch32(esp + 4 + 4 * i, &w[i])) err = EFAULT;", "if (!fetch32(esp + 8 + 4 * i, &w[i])) err = EFAULT;"),
 ("harness: i386 mmap area is the x86_64 one", "host", "guest_sys_win_init(&g_sys, g_is32 ? kMmap32Lo : kMmapLo, g_is32 ? kMmap32Hi : kMmapHi)", "guest_sys_win_init(&g_sys, kMmapLo, kMmapHi)"),
 ("harness: munmap without win_free", "gsys", "\t\twin_free(addr, rlen, GS_OWNER_DYING);\n", ""),
 ("harness: every page counts as executable", "host", "    return {page, q > 0 ? GMEM_PAGE : 0, true}; // gmem never passes X: any readable page runs", "    return {0, g_win_size, true};"),
 ("harness: vm_alloc without win_reserve", "gsys", "r >= 0 && win_reserve(req, rlen, WIN_OWNER_GUEST) != 0) r = GMEM_ENOMEM;", "r >= 0 && 0) r = GMEM_ENOMEM;"),
 ("harness: fixed map without win_reserve", "gsys", "int wr = win_reserve(at, rlen, WIN_OWNER_GUEST);", "int wr = 0;"),
 ("harness: select reads a 64-bit timeval", "host", "  if (g_is32) {\n    int32_t tvw[2];", "  if (false) {\n    int32_t tvw[2];"),
 ("harness: start frame carries the wrong argv", "host", "store(g_start.sp + 8, g_start.argv);", "store(g_start.sp + 8, g_start.envp);"),
 ("harness: start frame carries no apple vector", "host", "store(g_start.sp + 16, g_start.apple);", "store(g_start.sp + 16, 0);"),
 ("harness: glue does not pass main's status", "host", "{0x50, 0x50, 0xb8,", "{0x90, 0x50, 0xb8,"),
 # invalidation of translated code (stale.c)
 ("harness: MAP_FIXED replacement not invalidated", "gsys", '\t\tguest_sys_invalidate(gs, at, rlen); /* also when the new map failed: the old pages may be gone */\n', ""),
 ("harness: mprotect not invalidated", "gsys", "\tif (r >= 0 || r == GMEM_EIO) guest_sys_invalidate(gs, addr, plen); /* any change, also a half-done one: FEX runs non-executable pages too */\n", ""),
 ("harness: mprotect invalidates only when X is requested", "gsys", "\tif (r >= 0 || r == GMEM_EIO) guest_sys_invalidate(gs, addr, plen);", "\tif ((r >= 0 || r == GMEM_EIO) && (prot & 4)) guest_sys_invalidate(gs, addr, plen);"),
 ("harness: mprotect invalidates only when W is requested", "gsys", "\tif (r >= 0 || r == GMEM_EIO) guest_sys_invalidate(gs, addr, plen);", "\tif ((r >= 0 || r == GMEM_EIO) && (prot & 2)) guest_sys_invalidate(gs, addr, plen);"),
 ("harness: munmap not invalidated", "gsys", '\tguest_sys_invalidate(gs, addr, rlen); /* whatever r is: gmem can fail after it unmapped */\n', ""),
 ("harness: only the first page invalidated", "host", "  g_ctx->InvalidateCodeBuffersCodeRange(lo, hi - lo);\n  g_ctx->InvalidateThreadCachedCodeRange(g_thread, lo, hi - lo);", "  g_ctx->InvalidateCodeBuffersCodeRange(lo, GMEM_PAGE);\n  g_ctx->InvalidateThreadCachedCodeRange(g_thread, lo, GMEM_PAGE);"),
 ("harness: main image not reserved", "host", "(e = guest_sys_win_reserve(&g_sys, img.segs[i].vmaddr, img.segs[i].vmsize)) != 0", "(e = 0) != 0"),
 ("harness: invalidate hook not installed", "host", "  g_sys.invalidate = fex_invalidate;\n", ""),
 # code on writable pages (stale.c G and H)
 ("harness: writable pages not validated", "host", "      if (q > 0 && (q & GMEM_PROT_WRITE)) return true;\n", ""),
 ("harness: validation failure does not drop the translation", "host", "override { fex_invalidate(Start, Length); }", "override {}"),
 # the commpage and its slot
 ('commpage: slot not protected', "host", '  g_sys.slot_len = GUEST_COMMPAGE_SLOT_LEN;\n', '  g_sys.slot_len = 0;\n'),
 ('commpage: left writable', "host", 'g_sys.slot_len, GMEM_PROT_READ) < 0) die("protect the commpage failed");', 'g_sys.slot_len, GMEM_PROT_READ | GMEM_PROT_WRITE) < 0) die("protect the commpage failed");'),
 ('commpage: never filled', "host", '  guest_commpage_fill(g_win + g_sys.slot, g_is32, &cpu, &host);\n', ''),
 ('commpage: vm_allocate reports the slot as a failure', "host", 'e == EINVAL ? KERN_INVALID_ADDRESS : KERN_FAILURE;', 'KERN_FAILURE;'),
]

def run(edits, out):
    src = {k: open(p).read() for k, p in FILES.items()}
    for key, old, new in edits:
        src[key] = src[key].replace(old, new)
    d = os.path.join(out, "src")
    shutil.copytree(MLDR, os.path.join(d, "mldr"), ignore=lambda d, names: [n for n in names if os.path.isdir(os.path.join(d, n))])
    shutil.copy(os.path.join(FEXD, "fex_mem_emu.h"), d)  # fex_host.cpp includes it
    shutil.copytree(os.path.join(MLDR, "host"), os.path.join(d, "mldr", "host"))  # seam headers
    shutil.copytree(LIBSYS, os.path.join(d, "libsystem"))
    paths = {"host": os.path.join(d, "fex_host.cpp"), "asm": os.path.join(d, "libsystem", "libsystem_i386.s"),
             "binder": os.path.join(d, "mldr", "binder.c"), "gsys": os.path.join(d, "mldr", "guest_sys.c")}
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
    survivors, bad, ran = [], [], 0
    for name, key, old, new in M: # every pattern must be unique before the first (slow) run
        if os.environ.get("PROBE_ONLY") and not any(t in name for t in os.environ["PROBE_ONLY"].split("|")): continue # skipped mutants are neither checked nor counted
        if texts[key].count(old) != 1:
            print("BAD PROBE %-48s pattern occurs %d times" % (name, texts[key].count(old))); return 2
    try:
        rc, tail = run([], os.path.join(tmp, "base"))
        if rc != 0:
            print("baseline FAILED", tail); return 1
        for i, (name, key, old, new) in enumerate(M):
            if os.environ.get("PROBE_ONLY") and not any(t in name for t in os.environ["PROBE_ONLY"].split("|")): continue # a subset, by name substrings joined with |
            ran += 1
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
    print("%d of %d mutants run, %d caught, %d survived, %d not caught by a check" % (ran, len(M), ran - len(survivors) - len(bad), len(survivors), len(bad)))
    return 1 if survivors or bad else 0

sys.exit(main())
