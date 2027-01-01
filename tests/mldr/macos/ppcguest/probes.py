#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Each mutant edits one source in a scratch copy; run.sh must fail at a check (exit 4), not at the compiler. Python -I, about 15 s each.
# Env as run.sh (PPC_OUT, PPC_PREFIX, ...); the scratch copies are passed through SRC_DIR, PPCG_HOST_SRC and PPCG_MLDR_DIR.

import os, shutil, subprocess, sys, tempfile

# Printed at the end: mutants that are equivalent or not observable, so "all caught" is not read as "all behaviour pinned".
UNPROBED = [
    "harness: pipe close(p[1]) when own_fd(p[0]) fails: it only releases a host fd the guest never sees, so no guest result differs; a test would need the harness's own fd count",
    "harness: fcntl stdio mask 0 for F_SETFL: redundant with the shares_stdio refusal, and F_SETFD on stdio changes only per-fd flags that no test reads",
    "harness: pread and pwrite stdio masks (1 and 6): reading fd 0 or writing fd 1 or 2 through them is not exercised by a guest",
    "harness: F_GETPATH out-length (strlen + 1 against the full buffer): the guest buffers are always large enough or wholly unmapped",
    "harness: kill of a nonexistent pid with a signal other than 0 is EPERM, where the kernel says ESRCH: the policy answers before the lookup; documented in PROVENANCE",
    "mmap length 0, munmap or mprotect at an unaligned address accepted by the harness: gmem refuses the same inputs with the same EINVAL (equivalent; the guests pin the results)",
    "libsystem nanosleep bge: nsec >= 1e9 reaches select with usec >= 1e6, which the host rejects with the same EINVAL (equivalent)",
    "g_fds left set after close: the host fd is closed, so every later use fails with the same EBADF (equivalent, assumes the harness opens no fd itself)",
    "a 4K page not mapped inside a populated 16K host page stays reachable by guest loads and stores (gmem limit by design, see GMEM.md); only syscalls check the table",
    "host_fd `fd < sizeof g_fds` as `<=`: fd 256 reads the byte after the table; UNTESTED (the layout of the next static is not pinned)",
    "libsystem getcwd: F_GETPATH error flag lost (the li r31, 0 marker): only a failing F_GETPATH on an open directory shows it (rmdir stub is present now; still unprobed)",
    "harness: getuid/geteuid/getgid/getegid/getppid swapped with each other: the values are equal on the test host or only range-checked",
    "harness: st_lspare and st_qspare offsets in the ppc struct stat: the host reports zero for all three, so a displaced field is not visible",
    "harness: swtch_pri result register and the instruction skip: the libsystem stub zeroes r3 after the trap whatever the harness left",
    "harness: dup2 `a1 < 3` clause: redundant while the harness holds the stdio fds open (the other clause refuses the same calls)",
    "harness: ioctl FIONBIO byte swap: the argument is a boolean, 0 and 1 survive a swap as non-zero or zero alike",
    "harness: ioctl TIOCGWINSZ swap loop: no test fd is a terminal, so the host call fails before the copy-out",
    "rebase ADD_ADDR_IMM_SCALED (0x40) scaling: this ld64 never emits it for ppc, so no ppc test reaches it; UNTESTED here (tests/mldr/macos/binder_run.sh covers the shared code for 64-bit)",
]

HERE = os.path.dirname(os.path.abspath(__file__))
MLDR = os.path.join(HERE, "..", "..", "..", "..", "src", "startup", "mldr", "macos")
FILES = {"host": os.path.join(HERE, "ppcg_host.c"), "asm": os.path.join(HERE, "libsystem_ppc.s"),
         "binder": os.path.join(MLDR, "binder.c"), "mapper": os.path.join(MLDR, "macho_map.c"),
         "fatwalk": os.path.join(MLDR, "..", "fat_slice.c"),  # macho_map.c includes it; the scratch copy beside macho_map.c wins the quoted include
         "gsys": os.path.join(MLDR, "guest_sys.c")}
# (name, file key, old, new); old must occur exactly once
M = [
 ("libsystem: write number wrong", "asm", "STUB write, 4\n", "STUB write, 20\n"),
 ("libsystem: read number wrong", "asm", "STUB read, 3\n", "STUB read, 20\n"),
 ("libsystem: carry (CR0.SO) ignored", "asm", "_$0:\n\tli r0, $1\n\tsc\n\tb Lseterr\n\tblr\n\t.endmacro", "_$0:\n\tli r0, $1\n\tsc\n\tblr\n\tblr\n\t.endmacro"),
 ("libsystem: carry (CR0.SO) ignored (constant-argument stubs)", "asm", "\tli r0, $1\n\tsc\n\tb Lseterr\n\tblr\n\t.endmacro\n\n\tSTUB write", "\tli r0, $1\n\tsc\n\tblr\n\tblr\n\t.endmacro\n\n\tSTUB write"),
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
 ("harness: every fd reachable", "gsys", "fd < sizeof gs->fds && gs->fds[fd]", "fd < sizeof gs->fds"),
 ("harness: lseek ignores whence", "host", "(int)a3);\n\t\tif (r < 0)", "0);\n\t\tif (r < 0)"),
 ("harness: lseek offset halves swapped", "host", "lseek(fd, (off_t)(((uint64_t)a1 << 32) | a2), (int)a3)", "lseek(fd, (off_t)(((uint64_t)a2 << 32) | a1), (int)a3)"),
 ("harness: lseek result high word not returned", "host", "return succeed(cpu, (uint32_t)((uint64_t)r >> 32));", "return succeed(cpu, 0);"),
 ("harness: lseek result low word not returned", "host", "\t\tcpu->gpr[4] = (uint32_t)((uint64_t)r);\n", ""),
 ("harness: W+X mmap allowed", "gsys", "\tif ((prot & 2) && (prot & 4)) return EACCES;\n", ""),
 ("harness: mmap flags unchecked", "gsys", "(flags & ~(kinds | GS_MAP_FIXED | GS_MAP_ANON)) || ", ""),
 ("harness: win_alloc result discarded", "gsys", '\t\tif (win_alloc(rlen, unit, WIN_OWNER_GUEST, &at) != 0) {\n', '\t\tif (win_alloc(rlen, unit, WIN_OWNER_GUEST, &(uint64_t){ 0 }) != 0) {\n'),
 ("harness: munmap without win_free", "gsys", "\t\twin_free(addr, rlen, GS_OWNER_DYING);\n", ""),
 ("harness: main image not reserved", "host", "(e = guest_sys_win_reserve(&g_gs, img.segs[i].vmaddr, img.segs[i].vmsize)) != 0", "(e = 0) != 0"),
 ("harness: vm_alloc without win_reserve", "gsys", "r >= 0 && win_reserve(req, rlen, WIN_OWNER_GUEST) != 0) r = GMEM_ENOMEM;", "r >= 0 && 0) r = GMEM_ENOMEM;"),
 ("harness: mmap of an fd the guest did not open", "gsys", "(hfd = guest_sys_host_fd(gs, (uint64_t)(uint32_t)fd, 0)) < 0", "(hfd = (int)fd) < 0"),
 ("harness: window check dropped", "gsys", "return g < gs->win_size && len <= gs->win_size - g;", "return true;"),
 ("harness: mprotect length not rounded", "gsys", "const uint64_t plen = (len + GMEM_PAGE - 1) & ~(uint64_t)(GMEM_PAGE - 1);", "const uint64_t plen = len;"),
 ("harness: --alarm accepts 0", "host", "|| v == 0 || v > 3600", "|| v > 3600"),
 ("harness: dependency check accepts any name", "host", '|| !g_libsystem) die("no mapping', '&& 0) die("no mapping'),
 ("harness: argc off by one in the start vector", "host", "put32(v + 4 * k++, (uint32_t)nav);", "put32(v + 4 * k++, (uint32_t)nav + 1);"),
 ("harness: no apple vector", "host", "\tput32(v + 4 * k++, pv[0]);\n", "\tput32(v + 4 * k++, 0);\n"),
 ("harness: stack not 16-byte aligned", "host", "uint32_t sp = (top & ~15u)", "uint32_t sp = (top & ~3u)"),
 ("libsystem: openat number wrong", "asm", "STUB openat, 463\n", "STUB openat, 999\n"),
 ("libsystem: unlink number wrong", "asm", "STUB unlink, 10\n", "STUB unlink, 999\n"),
 ("libsystem: chdir number wrong", "asm", "STUB chdir, 12\n", "STUB chdir, 999\n"),
 ("libsystem: getuid number wrong", "asm", "STUB getuid, 24\n", "STUB getuid, 999\n"),
 ("libsystem: geteuid number wrong", "asm", "STUB geteuid, 25\n", "STUB geteuid, 999\n"),
 ("libsystem: access number wrong", "asm", "STUB access, 33\n", "STUB access, 999\n"),
 ("libsystem: getppid number wrong", "asm", "STUB getppid, 39\n", "STUB getppid, 999\n"),
 ("libsystem: dup number wrong", "asm", "STUB dup, 41\n", "STUB dup, 999\n"),
 ("libsystem: getegid number wrong", "asm", "STUB getegid, 43\n", "STUB getegid, 999\n"),
 ("libsystem: getgid number wrong", "asm", "STUB getgid, 47\n", "STUB getgid, 999\n"),
 ("libsystem: ioctl number wrong", "asm", "STUB ioctl, 54\n", "STUB ioctl, 999\n"),
 ("libsystem: dup2 number wrong", "asm", "STUB dup2, 90\n", "STUB dup2, 999\n"),
 ("libsystem: fcntl number wrong", "asm", "STUB fcntl, 92\n", "STUB fcntl, 999\n"),
 ("libsystem: pread number wrong", "asm", "STUB pread, 153\n", "STUB pread, 999\n"),
 ("libsystem: pwrite number wrong", "asm", "STUB pwrite, 154\n", "STUB pwrite, 999\n"),
 ("libsystem: stat number wrong", "asm", "STUB stat, 188", "STUB stat, 999"),
 ("libsystem: fstat number wrong", "asm", "STUB fstat, 189", "STUB fstat, 999"),
 ("libsystem: lstat number wrong", "asm", "STUB lstat, 190", "STUB lstat, 999"),
 ("libsystem: mmap number wrong", "asm", "STUB mmap, 197\n", "STUB mmap, 999\n"),
 ("libsystem: munmap number wrong", "asm", "STUB munmap, 73\n", "STUB munmap, 999\n"),
 ("libsystem: mprotect number wrong", "asm", "STUB mprotect, 74\n", "STUB mprotect, 999\n"),
 ("libsystem: lseek number wrong", "asm", "STUB lseek, 199\n", "STUB lseek, 999\n"),
 ("libsystem: getpid number wrong", "asm", "STUB getpid, 20\n", "STUB getpid, 999\n"),
 ("libsystem: kill number wrong", "asm", "STUBC kill, 37, r5, 1\n", "STUBC kill, 999, r5, 1\n"),
 ("libsystem: kill POSIX flag 0", "asm", "STUBC kill, 37, r5, 1\n", "STUBC kill, 37, r5, 0\n"),
 ("libsystem: gettimeofday number wrong", "asm", "STUBC gettimeofday, 116, r5, 0\n", "STUBC gettimeofday, 999, r5, 0\n"),
 ("libsystem: gettimeofday third argument 1", "asm", "STUBC gettimeofday, 116, r5, 0\n", "STUBC gettimeofday, 116, r5, 1\n"),
 ("libsystem: kill pid argument clobbered", "asm", "STUBC kill, 37, r5, 1\n", "STUBC kill, 37, r3, 1\n"),
 ("libsystem: pipe number wrong", "asm", "\tli r0, 42\n", "\tli r0, 999\n"),
 ("libsystem: pipe second fd taken from r3", "asm", "\tstw r4, 4(r5)\n", "\tstw r3, 4(r5)\n"),
 ("libsystem: pipe returns the first fd", "asm", "\tstw r4, 4(r5)\n\tli r3, 0\n", "\tstw r4, 4(r5)\n"),
 ("libsystem: pipe pointer not saved", "asm", "\tstw r3, -8(r1)\n\tli r0, 42\n", "\tli r0, 42\n"),
 ("libsystem: sched_yield trap number wrong", "asm", "\tli r0, -59\n", "\tli r0, -999\n"),
 ("libsystem: sched_yield result not 0", "asm", "\tsc\n\tli r3, 0\n\tblr\n\n; char *getcwd", "\tsc\n\tli r3, 1\n\tblr\n\n; char *getcwd"),
 ("libsystem: getcwd NULL buffer accepted", "asm", "\tcmpwi r28, 0\n\tbeq Lgetcwd_inval\n", ""),
 ("libsystem: getcwd size 0 accepted", "asm", "\tcmpwi r29, 0\n\tbeq Lgetcwd_inval\n", ""),
 ("libsystem: getcwd open number wrong", "asm", "\tli r5, 0\n\tli r0, 5\n", "\tli r5, 0\n\tli r0, 999\n"),
 ("libsystem: getcwd F_GETPATH command wrong", "asm", "\tli r4, 50\n", "\tli r4, 9999\n"),
 ("libsystem: getcwd does not close", "asm", "\tli r0, 6\n", "\tli r0, 999\n"),
 ("libsystem: getcwd size boundary", "asm", "\tbgt Lgetcwd_range\n", "\tbge Lgetcwd_range\n"),
 ("libsystem: getcwd ERANGE errno", "asm", "\tli r3, 34\n", "\tli r3, 12\n"),
 ("libsystem: getcwd copies nothing", "asm", "\tstbx r8, r28, r7\n", "\tnop\n"),
 ("libsystem: getcwd EINVAL errno", "asm", "Lgetcwd_inval:\n\tli r3, 22\n", "Lgetcwd_inval:\n\tli r3, 12\n"),
 ("libsystem: getcwd returns without restoring r28 to r31", "asm", "\tlmw r28, 1088(r1)\n", "\tnop\n"),
 ("harness: openat directory fd not checked", "gsys", "(dirfd = guest_sys_host_fd(gs, (uint32_t)dirfd_arg, 0)) < 0", "(dirfd = (int32_t)dirfd_arg) < -9999"),
 ("harness: openat mode read from the flags", "gsys", "int fd = openat(dirfd, path, flags, (mode_t)mode);", "int fd = openat(dirfd, path, flags, (mode_t)flags);"),
 ("harness: kill signals any pid", "gsys", "\tif (sig != 0 && pid != getpid()) return EPERM;\n", ""),
 ("harness: kill ignores the POSIX flag", "gsys", "if (posix != 1) {", "if (0) {"),
 ("harness: kill signal range unchecked", "gsys", "\tif (sig < 0 || sig >= 32) return EINVAL;\n", ""),
 ("harness: dup2 replaces any host fd", "gsys", " || (!gs->fds[to] && fcntl((int)to, F_GETFD) != -1)", ""),
 ("harness: dup2 result not recorded", "gsys", "\tgs->fds[to] = true;\n\tgs->stdio_dup[to] = alias;\n", "\tgs->stdio_dup[to] = alias;\n"),
 ("harness: any ioctl forwarded", "gsys", "if (cmd != GS_FIONREAD && cmd != GS_FIONBIO && cmd != GS_FIOCLEX && cmd != GS_FIONCLEX &&\n\t    cmd != GS_TIOCGWINSZ && cmd != GS_TIOCGETA_32 && cmd != GS_TIOCGETA_64) {", "if (0) {"),
 ("harness: any fcntl command forwarded", "gsys", "if (cmd != F_DUPFD && cmd != F_DUPFD_CLOEXEC && cmd != F_GETFD && cmd != F_SETFD && cmd != F_GETFL && cmd != F_SETFL && cmd != F_GETPATH) {", "if (0) {"),
 ("harness: ioctl FIONREAD not byte-swapped", "host", "\t\t\tput32(dst, (uint32_t)v);", "\t\t\tmemcpy(dst, &v, 4);"),
 ("harness: gettimeofday third argument ignored", "host", "if (a2) die(\"unsupported guest gettimeofday", "if (0) die(\"unsupported guest gettimeofday"),
 ("harness: gettimeofday usec dropped", "host", "put32((uint8_t *)guest_ptr(a0, 8) + 4, (uint32_t)tv.tv_usec);", "put32((uint8_t *)guest_ptr(a0, 8) + 4, 0);"),
 ("harness: gettimeofday with a zone on the guest thread", "host", "if (guest_tod(&tv) != 0)", "if (gettimeofday(&tv, &(struct timezone){ 0, 0 }) != 0)"),
 ("harness: gettimeofday tz range unchecked", "host", "(a1 && !guest_ok(a1, 8, GMEM_PROT_WRITE))", "0"),
 ("harness: stat range unchecked", "host", "\tif (!guest_ok(g, sizeof b, GMEM_PROT_WRITE)) return EFAULT;\n", ""),
 ("harness: stat inode overflow not refused", "host", "\tif (st->st_ino > UINT32_MAX) return EOVERFLOW;\n", ""),
 ("harness: stat and lstat swapped", "host", "(no == SYS_stat_ppc ? stat(path, &st) : lstat(path, &st))", "(no == SYS_stat_ppc ? lstat(path, &st) : stat(path, &st))"),
 ("harness: stat mode and nlink little-endian", "host", "put16(b + 8, st->st_mode); put16(b + 10, st->st_nlink);", "memcpy(b + 8, &st->st_mode, 2); put16(b + 10, st->st_nlink);"),
 ("harness: stat inode and mode swapped", "host", "put32(b + 4, (uint32_t)st->st_ino); put16(b + 8, st->st_mode);", "put32(b + 8, (uint32_t)st->st_ino); put16(b + 4, st->st_mode);"),
 ("harness: stat timespec nsec dropped", "host", "put32(b + 44, (uint32_t)st->st_ctimespec.tv_nsec);", "put32(b + 44, 0);"),
 ("harness: stat mtime and ctime swapped", "host", "put32(b + 32, (uint32_t)st->st_mtimespec.tv_sec);", "put32(b + 32, (uint32_t)st->st_ctimespec.tv_sec);"),
 ("harness: stat size high word dropped", "host", "put64(b + 48, (uint64_t)st->st_size);", "put64(b + 48, (uint32_t)st->st_size);"),
 ("harness: stat blocks and size swapped", "host", "put64(b + 48, (uint64_t)st->st_size); put64(b + 56, (uint64_t)st->st_blocks);", "put64(b + 56, (uint64_t)st->st_size); put64(b + 48, (uint64_t)st->st_blocks);"),
 ("harness: stat blksize and flags swapped", "host", "put32(b + 64, (uint32_t)st->st_blksize); put32(b + 68, st->st_flags);", "put32(b + 68, (uint32_t)st->st_blksize); put32(b + 64, st->st_flags);"),
 ("harness: stat uid and gid swapped", "host", "put32(b + 12, st->st_uid); put32(b + 16, st->st_gid);", "put32(b + 16, st->st_uid); put32(b + 12, st->st_gid);"),
 ("harness: stat rdev dropped", "host", "put32(b + 20, (uint32_t)st->st_rdev);", ""),
 ("harness: stat dev dropped", "host", "put32(b + 0, (uint32_t)st->st_dev);", ""),
 ("harness: pread offset low word dropped", "host", "const off_t off = (off_t)(((uint64_t)a3 << 32) | a4);", "const off_t off = (off_t)((uint64_t)a3 << 32);"),
 ("harness: pread offset high word dropped", "host", "const off_t off = (off_t)(((uint64_t)a3 << 32) | a4);", "const off_t off = (off_t)a4;"),
 ("harness: pread without a page check", "host", "else if (!guest_ok(a1, a2, rd ? GMEM_PROT_WRITE : GMEM_PROT_READ)) n = (errno = EFAULT, -1);", ""),
 ("harness: pipe second fd not returned in r4", "host", "\t\tcpu->gpr[4] = (uint32_t)r1;\n", ""),
 ("harness: pipe second fd not recorded", "gsys", "if ((err = guest_sys_own_fd(gs, p[1], r1))) {", "if ((*r1 = (uint64_t)p[1], err = 0)) {"),
 ("harness: access mode ignored", "host", "access(path, (int)a1)", "access(path, 0)"),
 ("harness: unlink does chdir", "host", "no == SYS_unlink ? unlink(path) : no == SYS_chdir ? chdir(path)", "no == SYS_unlink ? chdir(path) : no == SYS_chdir ? chdir(path)"),
 ("harness: dup of a stdio fd not tracked", "gsys", "\tif (!err) gs->stdio_dup[fd] = alias;\n", ""),
 ("harness: dup2 of a stdio fd not tracked", "gsys", "\tgs->stdio_dup[to] = alias;\n\t*ret = to;", "\t*ret = to;"),
 ("harness: F_DUPFD of a stdio fd not tracked", "gsys", "\t\tif (!err) gs->stdio_dup[r] = alias;\n", ""),
 ("harness: FIONBIO allowed on stdio", "gsys", " || (cmd == GS_FIONBIO && guest_sys_shares_stdio(gs, a))", ""),
 ("harness: F_SETFL allowed on stdio dups", "gsys", " || (cmd == F_SETFL && guest_sys_shares_stdio(gs, a))", ""),
 ("harness: only fd 0 to 2 count as stdio", "gsys", "return fd < 3 || (fd < sizeof gs->stdio_dup && gs->stdio_dup[fd]);", "return fd < 3;"),
 ("harness: open of /dev/fd entries allowed", "gsys", "if (guest_sys_opens_dev_fd(path, AT_FDCWD, 0)) return EACCES;", "if (0) return EACCES;"),
 ("harness: openat of /dev/fd entries allowed", "gsys", "if (guest_sys_opens_dev_fd(path, dirfd, 0)) return EACCES;", "if (0) return EACCES;"),
 ("harness: /dev/fd symlinks not followed", "gsys", "\tconst ssize_t n = readlink(full, link, sizeof link - 1);", "\tconst ssize_t n = -1;"),
 ("harness: /dev/fd symlink depth limit 1", "gsys", "\tif (depth >= 8) return true;", "\tif (depth >= 1) return true;"),
 ("harness: /dev/fd symlink chain too long fails open", "gsys", "\tif (depth >= 8) return true;", "\tif (depth >= 8) return false;"),
 ("harness: bare name checked as a full path, not in the cwd", "gsys", "\tif (full[0] != '/' && realpath(\".\", res) && is_dev_fd_path(res)) return true;\n", ""),
 ("harness: relative symlink target taken from the cwd", "gsys", 'else snprintf(tgt, sizeof tgt, "%.*s%s", dlen, full, link);', 'else snprintf(tgt, sizeof tgt, "%s", link);'),
 ("harness: directory fd not joined to the path", "gsys", 'snprintf(full, sizeof full, "%s/%s", dir, path);', 'snprintf(full, sizeof full, "%s", path);'),
 ("harness: FIOCLEX allowed on stdio", "gsys", "cmd == GS_FIOCLEX || cmd == GS_FIONCLEX ? 0 : 7", "7"),
 ("libsystem: pipe carry (CR0.SO) ignored", "asm", "\tli r0, 42\n\tsc\n\tb Lseterr\n", "\tli r0, 42\n\tsc\n\tnop\n"),
 ("libsystem: getcwd copies one byte too many", "asm", "\tcmplw r7, r6\n\tblt 5b\n", "\tcmplw r7, r6\n\tble 5b\n"),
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
 ("harness: open path bytes unchecked", "gsys", "\t\tif (gs->use_gmem && gmem_pin((uint64_t)p, 1, GMEM_PROT_READ) != 0) return EFAULT;\n\t\tout[i] = *(const char *)p;\n\t\tif (gs->use_gmem) gmem_unpin((uint64_t)p, 1);\n", "\t\tout[i] = *(const char *)p;\n"),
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
 ("binder: a bind stream may end mid-state", "binder", '\t\tif (p >= end && acted && (img->arch->end_is_done || (psize(img) == 4 && img->bind_size % 4 == 0))) return;', '\t\tif (p >= end && (img->arch->end_is_done || (psize(img) == 4 && img->bind_size % 4 == 0))) return;'),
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
    shutil.copytree(os.path.join(MLDR, "host"), os.path.join(d, "mldr", "host"))  # seam headers
    shutil.copytree(HERE, os.path.join(d, "ppcguest"), ignore=shutil.ignore_patterns("__pycache__"))
    paths = {"host": os.path.join(d, "ppcguest", "ppcg_host.c"), "asm": os.path.join(d, "ppcguest", "libsystem_ppc.s"),
             "binder": os.path.join(d, "mldr", "binder.c"), "mapper": os.path.join(d, "mldr", "macho_map.c"),
             "fatwalk": os.path.join(d, "mldr", "fat_slice.c"), "gsys": os.path.join(d, "mldr", "guest_sys.c")}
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
    survivors, bad, ran = [], [], 0
    for name, key, old, new in M: # every pattern must be unique before the first (slow) run
        if os.environ.get("PROBE_ONLY") and not any(t in name for t in os.environ["PROBE_ONLY"].split("|")): continue # skipped mutants are neither checked nor counted
        if texts[key].count(old) != 1:
            print("BAD PROBE %-52s pattern occurs %d times" % (name, texts[key].count(old))); return 2
    try:
        rc, tail = run([], os.path.join(tmp, "base"))
        if rc != 0:
            print("baseline FAILED", tail); return 1
        for i, (name, key, old, new) in enumerate(M):
            if os.environ.get("PROBE_ONLY") and not any(t in name for t in os.environ["PROBE_ONLY"].split("|")): continue # a subset, by name substrings joined with |
            ran += 1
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
    print("%d of %d mutants run, %d caught, %d survived, %d not caught by a check" % (ran, len(M), ran - len(survivors) - len(bad), len(survivors), len(bad)))
    return 1 if survivors or bad else 0

sys.exit(main())
