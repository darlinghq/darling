#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Each mutant edits one source in a scratch copy; run.sh must fail at a check (exit 4), not at the compiler. Python -I, about 20 s each.

import os, shutil, subprocess, sys, tempfile

# Printed at the end: mutants that are equivalent or not observable, so "all caught" is not read as "all behaviour pinned".
UNPROBED = [
    "harness: pipe close(p[1]) when own_fd(p[0]) fails: it only releases a host fd the guest never sees, so no guest result differs; a test would need the harness's own fd count",
    "harness: fcntl stdio mask 0 for F_SETFL: redundant with the shares_stdio refusal, and F_SETFD on stdio changes only per-fd flags that no test reads",
    "harness: fdarg (the low 32 bits of an int fd): a guest passing garbage in the upper half is not exercised",
    "harness: pread and pwrite stdio masks (1 and 6): reading fd 0 or writing fd 1 or 2 through them is not exercised by a guest",
    "harness: F_GETPATH out-length (strlen + 1 against the full buffer): the guest buffers are always large enough or wholly unmapped",
    "harness: kill of a nonexistent pid with a signal other than 0 is EPERM, where the kernel says ESRCH: the policy answers before the lookup; documented in PROVENANCE",
    "libsystem nanosleep jae vs ja: nsec == 1e9 reaches select with usec 1000000, which the host rejects with the same EINVAL",
    "g_fds left set after close: the host fd is closed, so every later use fails with the same EBADF (assumes the harness opens no fd itself)",
    "binder.c read-only reprotect of __DATA_CONST for guest rows: JIT stores are unchecked, so nothing observes it",
    "g_start argc word in the start vector: main gets argc in rdi, nothing reads the vector word",
    "libsystem kill and gettimeofday: r10 not loaded from rcx: neither call has a fourth argument",
    "harness: dup2 `to < 3` clause: redundant while the harness holds the stdio fds open (the other clause refuses the same calls)",
    "libsystem getcwd: F_GETPATH carry ignored: only a failing F_GETPATH on an open directory shows it, and there is no rmdir stub to make one",
    "libsystem sched_yield: eax zeroed after the trap: the harness already returns 0 there",
    "harness: HalfBarrier unaligned handler type vs NonAtomic: both resume correctly on one thread, only cross-thread ordering of backpatched code differs",
    "harness: getuid/geteuid/getgid/getegid/getppid swapped with each other: the values are equal on the test host or only range-checked",
    "harness: the hook skipped after a gmem_unmap that returned an error (gmem can fail after it unmapped): no guest can make gmem_unmap fail late; guest_sys_run's unit2 injects it",
    "harness: fex_invalidate without the unique code-invalidation lock: FEX asserts it only in debug builds, and one guest thread cannot race itself",
]

HERE = os.path.dirname(os.path.abspath(__file__))
FEXD = os.path.join(HERE, "..", "..", "..", "..", "src", "startup", "mldr", "emu", "fex", "macos")
MLDR = os.path.join(HERE, "..", "..", "..", "..", "src", "startup", "mldr", "macos")
LIBSYS = os.path.join(HERE, "..", "..", "..", "..", "src", "startup", "mldr", "macos", "libsystem")
FILES = {"host": os.path.join(FEXD, "fex_host.cpp"), "asm": os.path.join(LIBSYS, "libsystem_x86_64.s"),
         "binder": os.path.join(MLDR, "binder.c"), "gsys": os.path.join(MLDR, "guest_sys.c")}

def _nums():
    out = []
    for name, num in [("read", 3), ("write", 4), ("open", 5), ("openat", 463), ("close", 6), ("unlink", 10), ("chdir", 12), ("getpid", 20),
                      ("getuid", 24), ("geteuid", 25), ("access", 33), ("getppid", 39), ("dup", 41), ("getegid", 43), ("getgid", 47),
                      ("ioctl", 54), ("mmap", 197), ("munmap", 73), ("mprotect", 74), ("dup2", 90), ("fcntl", 92), ("pread", 153),
                      ("pwrite", 154), ("lseek", 199), ("stat", 338), ("fstat", 339), ("lstat", 340)]:
        out.append(("libsystem: %s number wrong" % name, "asm", "STUB %s, %d" % (name, num), "STUB %s, 999" % name))
    out.append(("libsystem: kill number wrong", "asm", "STUBC kill, 37,", "STUBC kill, 999,"))
    out.append(("libsystem: gettimeofday number wrong", "asm", "STUBC gettimeofday, 116,", "STUBC gettimeofday, 999,"))
    return out

def _stub(name, num, pre):
    return (".globl _%s\n.p2align 4\n_%s:\n%s\tmovq %%rcx, %%r10\n\tmovl $(0x2000000 + %d), %%eax\n\tsyscall\n\tjc Lseterr\n\tret\n" % (name, name, pre, num))
# (name, file key, old, new); old must occur exactly once
M = _nums() + [
 ("libsystem: BSD class prefix wrong", "asm", "_\\name:\n\tmovq %rcx, %r10\n\tmovl $(0x2000000 + \\num), %eax", "_\\name:\n\tmovq %rcx, %r10\n\tmovl $(0x1000000 + \\num), %eax"),
 ("libsystem: BSD class prefix wrong (constant-argument stubs)", "asm", "\tmovl $\\val, \\reg\n\tmovq %rcx, %r10\n\tmovl $(0x2000000 + \\num), %eax", "\tmovl $\\val, \\reg\n\tmovq %rcx, %r10\n\tmovl $(0x1000000 + \\num), %eax"),
 ("libsystem: write number wrong", "asm", "STUB write, 4\n", "STUB write, 20\n"),
 ("libsystem: binder exits with another status", "asm", "movl $71, %edi", "movl $72, %edi"),
 ("libsystem: binder message one byte short", "asm", "movl $(Lnolazy_end - Lnolazy), %edx", "movl $(Lnolazy_end - Lnolazy - 1), %edx"),
 ("libsystem: binder says it on stdout", "asm", "movl $2, %edi\n\tleaq Lnolazy", "movl $1, %edi\n\tleaq Lnolazy"),
 ("libsystem: carry ignored", "asm", "_\\name:\n\tmovq %rcx, %r10\n\tmovl $(0x2000000 + \\num), %eax\n\tsyscall\n\tjc Lseterr\n", "_\\name:\n\tmovq %rcx, %r10\n\tmovl $(0x2000000 + \\num), %eax\n\tsyscall\n"),
 ("libsystem: carry ignored (constant-argument stubs)", "asm", "\tmovl $\\val, \\reg\n\tmovq %rcx, %r10\n\tmovl $(0x2000000 + \\num), %eax\n\tsyscall\n\tjc Lseterr\n", "\tmovl $\\val, \\reg\n\tmovq %rcx, %r10\n\tmovl $(0x2000000 + \\num), %eax\n\tsyscall\n"),
 ("libsystem: errno not stored", "asm", "movl %eax, (%rcx)\n\tmovq $-1, %rax", "movl $0, (%rcx)\n\tmovq $-1, %rax"),
 ("libsystem: __error returns another slot", "asm", "___error:\n\tleaq Lerrno(%rip), %rax", "___error:\n\tleaq Lerrno+4(%rip), %rax"),
 ("libsystem: r10 not loaded from rcx", "asm", "_\\name:\n\tmovq %rcx, %r10\n", "_\\name:\n"),
 ("libsystem: nanosleep select number wrong", "asm", "movl $(0x2000000 + 93), %eax", "movl $(0x2000000 + 999), %eax"),
 ("libsystem: nanosleep drops nsec", "asm", "\tdivq %rsi\n", "\txorl %eax, %eax\n"),
 ("binder: rebase skipped for the x86_64 row", "binder", "if (img->rebase_size) rebase(img);", "if (img->rebase_size && !img->arch->guest_mem) rebase(img);"),
 ("binder: ignores the guest window base", "binder", "(uint8_t *)(img->host_base + s->vmaddr + off)", "(uint8_t *)(s->vmaddr + off)"),
 ("binder: failure exits 1, not the harness status", "binder", "sys_exit(macho_die_status);", "sys_exit(1);"),
 ("harness: misaligned JIT access not handled", "host", "if (ha_fault_status(ctx) == HA_FAULT_ALIGN) {", "if (false) {"),
 ("harness: misaligned JIT access resumes past the retry", "host", "ha_fault_set_pc(uc, pc + *skip);", "ha_fault_set_pc(uc, pc + 4);"),
 ("harness: misaligned handler reads GPRs from x1", "host", "pc, ha_fault_gprs(uc));", "pc, ha_fault_gprs(uc) + 1);"),
 ("harness: misaligned handler takes every fault", "host", "if (ha_fault_status(ctx) == HA_FAULT_ALIGN) {", "if (true) {"),
 ("harness: error does not set CF", "host", "set_carry(r.err != 0);", "set_carry(false);"),
 ("harness: errno not returned in rax", "host", "= r.err ? static_cast<uint64_t>(r.err) : r.ret;", "= r.err ? 0 : r.ret;"),
 ("harness: 4th argument from rcx, not r10", "host", "s.gregs[FEXCore::X86State::REG_R10]", "s.gregs[FEXCore::X86State::REG_RCX]"),
 ("harness: read number wrong", "host", "kSysRead = 3,", "kSysRead = 0x103,"),
 ("harness: write without a page check", "host", "else if (!guest_ok(a1, a2, GMEM_PROT_READ)) { n = -1; errno = EFAULT; }", "else if (false) { n = -1; errno = EFAULT; }"),
 ("harness: read without a page check", "host", "else if (!guest_ok(a1, a2, GMEM_PROT_WRITE)) { n = -1; errno = EFAULT; }", "else if (false) { n = -1; errno = EFAULT; }"),
 ("harness: every fd reachable", "gsys", "fd < sizeof gs->fds && gs->fds[fd]", "fd < sizeof gs->fds"),
 ("harness: lseek ignores whence", "host", "lseek(fd, static_cast<off_t>(a1), static_cast<int>(a2))", "lseek(fd, static_cast<off_t>(a1), 0)"),
 ("harness: W+X mmap allowed", "gsys", "\tif ((prot & 2) && (prot & 4)) return EACCES;\n", ""),
 ("harness: mmap flags unchecked", "gsys", "(flags & ~(kinds | GS_MAP_FIXED | GS_MAP_ANON)) || ", ""),
 ("harness: win_alloc result discarded", "gsys", '\t\tif (win_alloc(rlen, unit, WIN_OWNER_GUEST, &at) != 0) {\n', '\t\tif (win_alloc(rlen, unit, WIN_OWNER_GUEST, &(uint64_t){ 0 }) != 0) {\n'),
 ("harness: munmap without win_free", "gsys", "\t\twin_free(addr, rlen, GS_OWNER_DYING);\n", ""),
 ("harness: every page counts as executable", "host", "    return {page, q > 0 ? GMEM_PAGE : 0, true}; // gmem never passes X: any readable page runs", "    return {0, g_win_size, true};"),
 ("harness: fixed map without win_reserve", "gsys", "int wr = win_reserve(at, rlen, WIN_OWNER_GUEST);", "int wr = 0;"),
 ("harness: mprotect is a no-op", "gsys", "long r = gmem_protect((uint64_t)gs->win + addr, plen, (unsigned)(prot & 3) | (prot & 4 ? GMEM_PROT_READ : 0));", "long r = 0;"),
 ("harness: shared maps not 16K aligned", "gsys", "\tuint64_t unit = shared ? GMEM_HOST_PAGE : GMEM_PAGE;\n", "\tuint64_t unit = GMEM_PAGE;\n"),
 ("harness: MAP_FIXED does not replace the old page", "gsys", '\t\tlong ur = wr ? 0 : gmem_unmap((uint64_t)gs->win + at, rlen); /* it can fail after it unmapped, so the hook runs either way */\n', "\t\tlong ur = 0;\n"),
 ("harness: MAP_FIXED validates the offset after unmapping", "gsys", "\tif (!(flags & GS_MAP_ANON) && (off < 0 || (off & (int64_t)(unit - 1)))) return EINVAL;\n", ""),
 ("harness: MAP_FIXED unmaps before checking the fd", "gsys", "\t\tif (!S_ISREG(st.st_mode)) return ENODEV;\n\t\t/* a dup of stdin or stdout can be a file the guest may use in one direction only: a shared map reads and, after\n\t\t * mprotect, writes it whatever prot says */\n\t\tif (shared && guest_sys_shares_stdio(gs, (uint64_t)(uint32_t)fd)) return EACCES;\n\t\tif ((fl & O_ACCMODE) == O_WRONLY || (shared && (prot & 2) && (fl & O_ACCMODE) != O_RDWR)) return EACCES;\n", ""),
 ("harness: zero-length write checks the pointer", "host", "    if (!a2) n = 0;\n    else if (!guest_ok(a1, a2, GMEM_PROT_READ)) { n = -1; errno = EFAULT; }\n    else {\n      GuestMemAccess ma(a1, a2, GMEM_PROT_READ);", "    if (!guest_ok(a1, a2, GMEM_PROT_READ)) { n = -1; errno = EFAULT; }\n    else {\n      GuestMemAccess ma(a1, a2, GMEM_PROT_READ);"),
 ("harness: mprotect length 0 fails", "gsys", "\tif (!plen) return 0;\n", ""),
 ("harness: mprotect length not rounded", "gsys", "const uint64_t plen = (len + GMEM_PAGE - 1) & ~(uint64_t)(GMEM_PAGE - 1);", "const uint64_t plen = len;"),
 ("harness: --alarm accepts 0", "host", "|| v == 0 || v > 3600", "|| v > 3600"),
 ("harness: argc off by one", "host", "g_start.argc = av.size();", "g_start.argc = av.size() + 1;"),
 ("harness: no apple vector", "host", "  pv.push_back(put(ap.c_str()));\n", ""),
 ("harness: glue does not pass main's status", "host", "{0x89, 0xc7, 0xb8,", "{0x90, 0x90, 0xb8,"),
 ("harness: call/return stack pointer unset", "host", "  g_thread->CurrentFrame->State.callret_sp = reinterpret_cast<uint64_t>(g_thread->CallRetStackBase) + kCallRet / 4;\n", ""),
 ("libsystem: open mode (rdx) dropped", "asm", "STUB open, 5\n", _stub("open", 5, "\txorl %edx, %edx\n")),
 ("libsystem: open mode read from rcx", "asm", "STUB open, 5\n", _stub("open", 5, "\tmovq %rcx, %rdx\n")),
 ("libsystem: openat mode (rcx) not moved to r10", "asm", "STUB openat, 463\n", _stub("openat", 463, "").replace("\tmovq %rcx, %r10\n", "")),
 ("libsystem: fcntl argument (rdx) dropped", "asm", "STUB fcntl, 92\n", _stub("fcntl", 92, "\txorl %edx, %edx\n")),
 ("libsystem: ioctl argument read from rcx", "asm", "STUB ioctl, 54\n", _stub("ioctl", 54, "\tmovq %rcx, %rdx\n")),
 ("libsystem: pread offset (rcx) not moved to r10", "asm", "STUB pread, 153\n", _stub("pread", 153, "").replace("\tmovq %rcx, %r10\n", "")),
 ("libsystem: kill POSIX flag 0", "asm", "STUBC kill, 37, %edx, 1", "STUBC kill, 37, %edx, 0"),
 ("libsystem: gettimeofday third argument 1", "asm", "STUBC gettimeofday, 116, %edx, 0", "STUBC gettimeofday, 116, %edx, 1"),
 ("libsystem: pipe number wrong", "asm", "movl $(0x2000000 + 42), %eax", "movl $(0x2000000 + 999), %eax"),
 ("libsystem: pipe second fd taken from eax", "asm", "movl %edx, 4(%rcx)", "movl %eax, 4(%rcx)"),
 ("libsystem: pipe returns the first fd", "asm", "\tmovl %edx, 4(%rcx)\n\txorl %eax, %eax\n", "\tmovl %edx, 4(%rcx)\n"),
 ("libsystem: sched_yield trap number wrong", "asm", "movl $(0x1000000 + 59), %eax", "movl $(0x1000000 + 999), %eax"),
 ("libsystem: getcwd NULL buffer accepted", "asm", "_getcwd:\n\ttestq %rdi, %rdi\n\tjz Lgetcwd_inval\n", "_getcwd:\n"),
 ("libsystem: getcwd size 0 accepted", "asm", "\ttestq %rsi, %rsi\n\tjz Lgetcwd_inval\n", ""),
 ("libsystem: getcwd open number wrong", "asm", "movl $(0x2000000 + 5), %eax\n\tsyscall\n\tjc Lgetcwd_fail", "movl $(0x2000000 + 999), %eax\n\tsyscall\n\tjc Lgetcwd_fail"),
 ("libsystem: getcwd F_GETPATH command wrong", "asm", "movl $50, %esi", "movl $9999, %esi"),
 ("libsystem: getcwd does not close", "asm", "movl $(0x2000000 + 6), %eax\n\tsyscall\n\ttestl", "movl $(0x2000000 + 999), %eax\n\tsyscall\n\ttestl"),
 ("libsystem: getcwd size boundary", "asm", "ja Lgetcwd_range", "jae Lgetcwd_range"),
 ("libsystem: getcwd ERANGE errno", "asm", "movl $34, %eax", "movl $12, %eax"),
 ("libsystem: getcwd copies nothing", "asm", "movb %al, (%rbx,%rdx)", "nop"),
 ("libsystem: getcwd EINVAL errno", "asm", "Lgetcwd_inval:\n\tmovl $22, %eax", "Lgetcwd_inval:\n\tmovl $12, %eax"),
 ("harness: kill signals any pid", "gsys", "\tif (sig != 0 && pid != getpid()) return EPERM;\n", ""),
 ("harness: kill ignores the POSIX flag", "gsys", "if (posix != 1) {", "if ((void)posix, 0) {"),
 ("harness: kill signal range unchecked", "gsys", "\tif (sig < 0 || sig >= 32) return EINVAL;\n", ""),
 ("harness: dup2 replaces any host fd", "gsys", " || (!gs->fds[to] && fcntl((int)to, F_GETFD) != -1)", ""),
 ("harness: dup2 result not recorded", "gsys", "\tgs->fds[to] = true;\n\tgs->stdio_dup[to] = alias;\n", "\tgs->stdio_dup[to] = alias;\n"),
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
 ("harness: stat range unchecked", "host", "  if (!guest_ok(g, sizeof st, GMEM_PROT_WRITE)) return EFAULT;\n", ""),
 ("harness: stat and lstat swapped", "host", "(nr == kSysStat ? stat(path, &st) : lstat(path, &st))", "(nr == kSysStat ? lstat(path, &st) : stat(path, &st))"),
 ("harness: pread offset ignored", "host", "pread(fd, guest_ptr(a1, a2), a2, static_cast<off_t>(a3))", "pread(fd, guest_ptr(a1, a2), a2, 0)"),
 ("harness: pwrite offset ignored", "host", "pwrite(fd, guest_ptr(a1, a2), a2, static_cast<off_t>(a3))", "pwrite(fd, guest_ptr(a1, a2), a2, 0)"),
 ("harness: pread without a page check", "host", "!guest_ok(a1, a2, rd ? GMEM_PROT_WRITE : GMEM_PROT_READ)", "false"),
 ("harness: pipe second fd not recorded", "gsys", "if ((err = guest_sys_own_fd(gs, p[1], r1))) {", "if ((*r1 = (uint64_t)p[1], err = 0)) {"),
 ("harness: pipe second fd not returned in rdx", "host", "    if (!r.err && nr == (kBsdClass | kSysPipe)) s.gregs[FEXCore::X86State::REG_RDX] = r.ret2;\n", ""),
 ("harness: openat directory fd not checked", "gsys", "(dirfd = guest_sys_host_fd(gs, (uint32_t)dirfd_arg, 0)) < 0", "(dirfd = (int32_t)dirfd_arg) < -9999"),
 ("harness: openat mode read from the flags", "gsys", "int fd = openat(dirfd, path, flags, (mode_t)mode);", "int fd = openat(dirfd, path, flags, (mode_t)flags); (void)mode;"),
 ("harness: access mode ignored", "host", "access(path, static_cast<int>(a1))", "access(path, 0)"),
 ("harness: fstat checks no fd", "host", "      if ((fd = host_fd(fdarg(a0), 7)) < 0) {\n        err = EBADF;\n        break;\n      }\n      if (fstat(", "      fd = static_cast<int>(a0);\n      if (fstat("),
 ("harness: tz written without a range check", "host", "guest_ok(a1, sizeof tz, GMEM_PROT_WRITE) && ", ""),
 ("harness: tz: failed write ignored", "host", "!(guest_ok(a1, sizeof tz, GMEM_PROT_WRITE) && write_guest_mem(a1, tz, sizeof tz))", "(guest_ok(a1, sizeof tz, GMEM_PROT_WRITE) && write_guest_mem(a1, tz, sizeof tz), false)"),
 ("harness: dup of a stdio fd not tracked", "gsys", "\tif (!err) gs->stdio_dup[fd] = alias;\n", "\t(void)alias;\n"),
 ("harness: dup2 of a stdio fd not tracked", "gsys", "\tgs->stdio_dup[to] = alias;\n\t*ret = to;", "\t(void)alias;\n\t*ret = to;"),
 ("harness: F_DUPFD of a stdio fd not tracked", "gsys", "\t\tif (!err) gs->stdio_dup[r] = alias;\n", "\t\t(void)alias;\n"),
 ("harness: FIONBIO allowed on stdio", "gsys", " || (cmd == GS_FIONBIO && guest_sys_shares_stdio(gs, a))", ""),
 ("harness: F_SETFL allowed on stdio dups", "gsys", " || (cmd == F_SETFL && guest_sys_shares_stdio(gs, a))", ""),
 ("harness: only fd 0 to 2 count as stdio", "gsys", "return fd < 3 || (fd < sizeof gs->stdio_dup && gs->stdio_dup[fd]);", "return (void)gs, fd < 3;"),
 ("harness: open of /dev/fd entries allowed", "gsys", "if (guest_sys_opens_dev_fd(path, AT_FDCWD, 0)) return EACCES;", "if (0) return EACCES;"),
 ("harness: openat of /dev/fd entries allowed", "gsys", "if (guest_sys_opens_dev_fd(path, dirfd, 0)) return EACCES;", "if (0) return EACCES;"),
 ("harness: /dev/fd symlinks not followed", "gsys", "\tconst ssize_t n = readlink(full, link, sizeof link - 1);", "\tconst ssize_t n = -1;"),
 ("harness: /dev/fd symlink depth limit 1", "gsys", "\tif (depth >= 8) return true;", "\tif (depth >= 1) return true;"),
 ("harness: /dev/fd symlink chain too long fails open", "gsys", "\tif (depth >= 8) return true;", "\tif (depth >= 8) return false;"),
 ("harness: relative symlink target taken from the cwd", "gsys", 'else snprintf(tgt, sizeof tgt, "%.*s%s", dlen, full, link);', 'else snprintf(tgt, sizeof tgt, "%.*s%s", dlen * 0, full, link);'),
 ("harness: directory fd not joined to the path", "gsys", 'snprintf(full, sizeof full, "%s/%s", dir, path);', 'snprintf(full, sizeof full, "%s", path);'),
 ("harness: FIOCLEX allowed on stdio", "gsys", "cmd == GS_FIOCLEX || cmd == GS_FIONCLEX ? 0 : 7", "7"),
 ("libsystem: pipe carry ignored", "asm", "\tpopq %rcx\n\tjc Lseterr\n", "\tpopq %rcx\n"),
 ("libsystem: getcwd copies one byte too many", "asm", "\tcmpq %rcx, %rdx\n\tjb 3b\n", "\tcmpq %rcx, %rdx\n\tjbe 3b\n"),
 ("harness: dependency check accepts any name", "host", '|| !g_libsystem) die("no mapping', '&& 0) die("no mapping'),
 # invalidation of translated code (stale.c)
 ("harness: MAP_FIXED replacement not invalidated", "gsys", '\t\tguest_sys_invalidate(gs, at, rlen); /* also when the new map failed: the old pages may be gone */\n', ""),
 ("harness: mprotect not invalidated", "gsys", "\tif (r >= 0 || r == GMEM_EIO) guest_sys_invalidate(gs, addr, plen); /* any change, also a half-done one: FEX runs non-executable pages too */\n", ""),
 ("harness: mprotect invalidates only when X is requested", "gsys", "\tif (r >= 0 || r == GMEM_EIO) guest_sys_invalidate(gs, addr, plen);", "\tif ((r >= 0 || r == GMEM_EIO) && (prot & 4)) guest_sys_invalidate(gs, addr, plen);"),
 ("harness: mprotect invalidates only when W is requested", "gsys", "\tif (r >= 0 || r == GMEM_EIO) guest_sys_invalidate(gs, addr, plen);", "\tif ((r >= 0 || r == GMEM_EIO) && (prot & 2)) guest_sys_invalidate(gs, addr, plen);"),
 ("harness: munmap not invalidated", "gsys", '\tguest_sys_invalidate(gs, addr, rlen); /* whatever r is: gmem can fail after it unmapped */\n', ""),
 ("harness: only the first page invalidated", "host", "  g_ctx->InvalidateCodeBuffersCodeRange(lo, hi - lo);\n  g_ctx->InvalidateThreadCachedCodeRange(g_thread, lo, hi - lo);", "  g_ctx->InvalidateCodeBuffersCodeRange(lo, GMEM_PAGE);\n  g_ctx->InvalidateThreadCachedCodeRange(g_thread, lo, GMEM_PAGE);"),
 ("harness: invalidate hook not installed", "host", "  g_sys.invalidate = fex_invalidate;\n", ""),
 ("harness: cwd /dev/fd not checked for a bare name", "gsys", "\tif (full[0] != '/' && realpath(\".\", res) && is_dev_fd_path(res)) return true;\n", ""),
 # code on writable pages (stale.c G and H)
 ("harness: writable pages not validated", "host", "      if (q > 0 && (q & GMEM_PROT_WRITE)) return true;\n", ""),
 ("harness: validation failure does not drop the translation", "host", "override { fex_invalidate(Start, Length); }", "override {}"),
 # the commpage and its slot
 ('commpage: slot not protected', "host", '  g_sys.slot_len = GUEST_COMMPAGE_SLOT_LEN;\n', '  g_sys.slot_len = 0;\n'),
 ('commpage: no alias for host reads', "host", 'g_sys.alias = g_is32 ? 0 : GUEST_COMMPAGE64;', 'g_sys.alias = 0;'),
 ('commpage: left writable', "host", 'g_sys.slot_len, GMEM_PROT_READ) < 0) die("protect the commpage failed");', 'g_sys.slot_len, GMEM_PROT_READ | GMEM_PROT_WRITE) < 0) die("protect the commpage failed");'),
 ('commpage: never filled', "host", '  guest_commpage_fill(g_win + g_sys.slot, g_is32, &cpu, &host);\n', ''),
 ('commpage: the slot\'s second page is not zero', "host", '  guest_commpage_fill(g_win + g_sys.slot, g_is32, &cpu, &host);\n', '  guest_commpage_fill(g_win + g_sys.slot, g_is32, &cpu, &host);\n  g_win[g_sys.slot + 0x1000] = 1;\n'),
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
    paths = {"host": os.path.join(d, "fex_host.cpp"), "asm": os.path.join(d, "libsystem", "libsystem_x86_64.s"),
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
    tmp = tempfile.mkdtemp(prefix="x86guest_probes_")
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
