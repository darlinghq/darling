#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Unit tests for src/startup/mldr/macos/guest_sys.{h,c}, tests/mldr/macos/regions.py, and single-mutation cross-harness proof.
# Env: OUT, FEX_OUT, PPC_OUT, PPC_PREFIX, DOLPHIN_PPC_SRC, JOBS.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/guest_sys}"
MLDR="$REPO/src/startup/mldr/macos"
LIBSYS_DIR="$MLDR/libsystem"
PPC_PREFIX="${PPC_PREFIX:-$REPO/build-macos/toolchain/prefix}"
[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
mkdir -p "$OUT"
fail() { echo "FAIL: $*"; exit 4; }

echo "== 1. guest_sys.{h,c} C unit tests (-O2 -Wall -Wextra -Werror)"
cat > "$OUT/unit.c" <<'EOF'
#include "guest_sys.h"
#include "gmem.h"

#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static void die_test(const char *fmt, ...)
{
	(void)fmt;
	_exit(70);
}

static void expect_die70(void (*fn)(struct guest_sys *), struct guest_sys *gs, const char *what)
{
	fflush(NULL);
	pid_t pid = fork();
	assert(pid >= 0);
	if (pid == 0) {
		fn(gs);
		_exit(0);
	}
	int st = 0;
	assert(waitpid(pid, &st, 0) == pid);
	assert(WIFEXITED(st) && WEXITSTATUS(st) == 70 && what);
}

static void act_oob_ptr(struct guest_sys *gs) { (void)guest_sys_ptr(gs, gs->win_size - 4, 8); }
static void act_kill_nonposix(struct guest_sys *gs) { (void)guest_sys_kill(gs, getpid(), 0, 0, "pc", 0x1000); }
static void act_bad_fcntl(struct guest_sys *gs) { int fd = -1; uint64_t r = 0; (void)guest_sys_fcntl_check(gs, 1, 999999, 0, "pc", 0x1000, &fd, &r); }
static void act_bad_ioctl(struct guest_sys *gs) { int fd = -1; (void)guest_sys_ioctl_check(gs, 1, 0x20007401u, "pc", 0x1000, &fd); }

static struct { int n; uint64_t addr, len; long prot; } rec; /* what the invalidate hook saw, and gmem's state at that moment */
static uint8_t *rec_win;
static void rec_hook(uint64_t addr, uint64_t len)
{
	rec.n++; rec.addr = addr; rec.len = len;
	rec.prot = gmem_query((uint64_t)rec_win + addr);
}

static uint8_t *setup_window(uint64_t win_size)
{
	void *raw = mmap(NULL, win_size + GMEM_HOST_PAGE, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
	assert(raw != MAP_FAILED);
	uint8_t *win = (uint8_t *)(((uintptr_t)raw + GMEM_HOST_PAGE - 1) & ~(GMEM_HOST_PAGE - 1));
	assert(munmap(win, win_size) == 0);
	assert(gmem_init((uint64_t)win, win_size) == 0);
	return win;
}

int main(int argc, char **argv)
{
	assert(argc == 2);
	const char *scratch = argv[1];
	const uint64_t win_size = 16ull << 20;
	uint8_t *win = setup_window(win_size);

	struct guest_sys gs = {
		.win = win,
		.win_size = win_size,
		.use_gmem = true,
		.allow_shared_fixed = true,
		.die_fn = die_test,
	};
	assert(guest_sys_win_init(&gs, 0x100000, 0x800000) == 0);

	/* window bounds and overflow */
	assert(guest_sys_in_window(&gs, 0, 16));
	assert(guest_sys_in_window(&gs, win_size - 4, 4));
	assert(!guest_sys_in_window(&gs, win_size - 4, 8));
	assert(!guest_sys_in_window(&gs, win_size, 0));
	assert(!guest_sys_in_window(&gs, UINT64_MAX - 8, 16));
	assert(guest_sys_ptr(&gs, 0x4000, 4) == win + 0x4000);
	expect_die70(act_oob_ptr, &gs, "oob ptr");

	/* 4K gmem check + mmap + MAP_FIXED validation order */
	uint64_t a = 0;
	assert(guest_sys_mmap(&gs, 0, 4096, 6, GS_MAP_PRIVATE | GS_MAP_ANON, -1, 0, &a) == EACCES);
	assert(guest_sys_mmap(&gs, 0, 4096, 3, GS_MAP_PRIVATE, -1, 0, &a) == EBADF);
	assert(guest_sys_mmap(&gs, 0, 4096, 3, GS_MAP_PRIVATE | GS_MAP_ANON | 0x8000, -1, 0, &a) == EINVAL);
	assert(guest_sys_mmap(&gs, 0, 8192, 3, GS_MAP_PRIVATE | GS_MAP_ANON, -1, 0, &a) == 0);
	assert(a == 0x100000);
	assert(guest_sys_ok(&gs, a, 8192, GMEM_PROT_WRITE));
	assert(gmem_unmap((uint64_t)win + a + 4096, 4096) == 0);
	assert(guest_sys_ok(&gs, a, 4096, GMEM_PROT_READ | GMEM_PROT_WRITE));
	assert(guest_sys_ok(&gs, a + 4096, 0, GMEM_PROT_WRITE));
	assert(!guest_sys_ok(&gs, a + 4096, 4, GMEM_PROT_READ));

	/* shared mmap uses 16K alignment (file-backed); fixed mmap refuses unaligned and validates before unmapping */
	char shm_p[PATH_MAX];
	snprintf(shm_p, sizeof shm_p, "%s/shm.bin", scratch);
	int shm_hfd = open(shm_p, O_CREAT | O_RDWR | O_TRUNC, 0600);
	assert(shm_hfd >= 0 && ftruncate(shm_hfd, (off_t)GMEM_HOST_PAGE) == 0 && close(shm_hfd) == 0);
	uint64_t shm_fd = 0;
	assert(guest_sys_open(&gs, shm_p, O_RDWR, 0, &shm_fd) == 0);
	assert(guest_sys_mmap(&gs, 0, 4096, 3, GS_MAP_SHARED | GS_MAP_ANON, -1, 0, &a) == EINVAL);
	assert(guest_sys_mmap(&gs, 0, 4096, 3, GS_MAP_SHARED, (int32_t)shm_fd, 4096, &a) == EINVAL);
	assert(guest_sys_mmap(&gs, 0, 4096, 3, GS_MAP_SHARED, (int32_t)shm_fd, 0, &a) == 0);
	assert((a & (GMEM_HOST_PAGE - 1)) == 0);
	assert(guest_sys_close(&gs, shm_fd) == 0);

	/* a dup of stdin or stdout (real files opened read-write) is never mapped shared, read-only or not; private still works */
	{
		char sp[PATH_MAX], chk[8] = { 0 };
		snprintf(sp, sizeof sp, "%s/stdio.bin", scratch);
		int sf = open(sp, O_CREAT | O_RDWR | O_TRUNC, 0600);
		assert(sf >= 0 && ftruncate(sf, (off_t)GMEM_HOST_PAGE) == 0 && pwrite(sf, "ABCD", 4, 0) == 4);
		int save0 = dup(0), save1 = dup(1);
		assert(save0 >= 3 && save1 >= 3 && dup2(sf, 0) == 0 && dup2(sf, 1) == 1 && close(sf) == 0);
		for (uint64_t src = 0; src < 2; src++) {
			uint64_t k[3] = { 0 }, m = 0;
			int hfd = 0;
			assert(guest_sys_dup(&gs, src, &k[0]) == 0);
			assert(guest_sys_dup2(&gs, src, 100 + src, &k[1]) == 0);
			assert(guest_sys_fcntl_check(&gs, src, F_DUPFD, 10, "t", 0, &hfd, &k[2]) == 0);
			assert(guest_sys_mmap(&gs, 0, 4096, 1, GS_MAP_SHARED, (int32_t)src, 0, &m) == EBADF); /* fd 0 to 2 themselves */
			for (int i = 0; i < 3; i++) {
				assert(guest_sys_mmap(&gs, 0, 4096, 1, GS_MAP_SHARED, (int32_t)k[i], 0, &m) == EACCES); /* shared read-only */
				assert(guest_sys_mmap(&gs, 0, 4096, 3, GS_MAP_SHARED, (int32_t)k[i], 0, &m) == EACCES); /* shared read-write */
				assert(pread(0, chk, 4, 0) == 4 && memcmp(chk, "ABCD", 4) == 0);
			}
			assert(guest_sys_mmap(&gs, 0, 4096, 1, GS_MAP_PRIVATE, (int32_t)k[0], 0, &m) == 0 && memcmp(win + m, "ABCD", 4) == 0);
			for (int i = 0; i < 3; i++) assert(guest_sys_close(&gs, k[i]) == 0);
		}
		assert(dup2(save0, 0) == 0 && dup2(save1, 1) == 1 && close(save0) == 0 && close(save1) == 0);
	}
	assert(guest_sys_mmap(&gs, 0x300800, 4096, 3, GS_MAP_FIXED | GS_MAP_PRIVATE | GS_MAP_ANON, -1, 0, &a) == EINVAL);
	assert(guest_sys_mmap(&gs, 0x300000, 4096, 3, GS_MAP_FIXED | GS_MAP_PRIVATE | GS_MAP_ANON, -1, 0, &a) == 0);
	*(volatile uint8_t *)(win + 0x300000) = 0x5a;
	assert(guest_sys_mmap(&gs, 0x300000, 4096, 3, GS_MAP_FIXED | GS_MAP_PRIVATE, -1, 0, &a) == EBADF);
	assert(guest_sys_ok(&gs, 0x300000, 4096, GMEM_PROT_READ) && *(volatile uint8_t *)(win + 0x300000) == 0x5a);
	assert(guest_sys_mmap(&gs, 0x300000, 4096, 3, GS_MAP_FIXED | GS_MAP_PRIVATE | GS_MAP_ANON, -1, 0, &a) == 0);
	assert(*(volatile uint8_t *)(win + 0x300000) == 0);

	/* the invalidate hook: after the change (failed maps and late unmap errors are in unit2 below) */
	uint64_t ia = 0;
	rec_win = win;
	gs.invalidate = rec_hook;
	assert(guest_sys_mmap(&gs, 0x400000, 4096, 3, GS_MAP_FIXED | GS_MAP_PRIVATE | GS_MAP_ANON, -1, 0, &ia) == 0);
	assert(rec.n == 1 && rec.addr == 0x400000 && rec.len == 4096 && rec.prot == 3); /* the new page was already mapped */
	assert(guest_sys_open(&gs, shm_p, O_RDWR, 0, &shm_fd) == 0);
	assert(guest_sys_mmap(&gs, 0x404000, 4096, 3, GS_MAP_FIXED | GS_MAP_SHARED, (int32_t)shm_fd, 0, &ia) == 0);
	assert(guest_sys_close(&gs, shm_fd) == 0);
	assert(guest_sys_mmap(&gs, 0x405000, 4096, 3, GS_MAP_FIXED | GS_MAP_PRIVATE | GS_MAP_ANON, -1, 0, &ia) != 0); /* part of a shared host page: unmap refused */
	rec.n = 0;
	assert(guest_sys_mmap(&gs, 0x404000, GMEM_HOST_PAGE, 3, GS_MAP_FIXED | GS_MAP_PRIVATE | GS_MAP_ANON, -1, 0, &ia) == 0);
	assert(rec.n == 1 && rec.addr == 0x404000 && rec.len == GMEM_HOST_PAGE);
	gs.invalidate = NULL;

	/* disallow shared/fixed mode (ppc posture) */
	gs.allow_shared_fixed = false;
	assert(guest_sys_mmap(&gs, 0, 4096, 3, GS_MAP_SHARED | GS_MAP_ANON, -1, 0, &a) == EINVAL);
	assert(guest_sys_mmap(&gs, 0x300000, 4096, 3, GS_MAP_FIXED | GS_MAP_PRIVATE | GS_MAP_ANON, -1, 0, &a) == EINVAL);

	/* fd ownership, stdio masks, shares_stdio propagation, dup2 host-fd guard */
	assert(guest_sys_host_fd(&gs, 0, 1) == 0);
	assert(guest_sys_host_fd(&gs, 1, 1) == -1);
	assert(guest_sys_host_fd(&gs, 1, 6) == 1);
	assert(guest_sys_host_fd(&gs, 17, 7) == -1);
	assert(guest_sys_host_fd(&gs, 256, 7) == -1);
	assert(guest_sys_own_fd(&gs, -1, &a) == EMFILE);

	int host_only_fd = open("/dev/null", O_RDONLY);
	assert(host_only_fd >= 3);
	assert(guest_sys_host_fd(&gs, (uint64_t)host_only_fd, 7) == -1);

	uint64_t d1 = 0, d2 = 0, d3 = 0, p0 = 0, p1 = 0;
	assert(guest_sys_dup(&gs, 1, &d1) == 0 && d1 >= 3);
	assert(guest_sys_shares_stdio(&gs, 1) && guest_sys_shares_stdio(&gs, d1));
	assert(guest_sys_dup2(&gs, 1, (uint64_t)host_only_fd, &d2) == EBADF);
	assert(guest_sys_dup2(&gs, 1, 2, &d2) == EBADF);
	int fd_out = -1;
	uint64_t fcntl_ret = 0;
	assert(guest_sys_fcntl_check(&gs, d1, F_SETFL, O_NONBLOCK, "pc", 0x1000, &fd_out, &fcntl_ret) == EBADF);
	assert(guest_sys_ioctl_check(&gs, d1, GS_FIONBIO, "pc", 0x1000, &fd_out) == EBADF);
	assert(guest_sys_ioctl_check(&gs, 1, GS_FIOCLEX, "pc", 0x1000, &fd_out) == EBADF);
	assert(guest_sys_fcntl_check(&gs, d1, F_DUPFD, 30, "pc", 0x1000, &fd_out, &d2) == 0 && d2 >= 30);
	assert(guest_sys_shares_stdio(&gs, d2));
	assert(guest_sys_dup2(&gs, d2, 40, &d3) == 0 && d3 == 40 && guest_sys_shares_stdio(&gs, d3));
	assert(guest_sys_close(&gs, d1) == 0 && guest_sys_close(&gs, d1) == EBADF);
	assert(guest_sys_close(&gs, d2) == 0 && guest_sys_close(&gs, d3) == 0);
	assert(guest_sys_close(&gs, 1) == EBADF);
	assert(guest_sys_pipe(&gs, &p0, &p1) == 0 && p0 != p1);
	assert(!guest_sys_shares_stdio(&gs, p0) && !guest_sys_shares_stdio(&gs, p1));
	assert(guest_sys_close(&gs, p0) == 0 && guest_sys_close(&gs, p1) == 0);
	close(host_only_fd);

	/* /dev/fd detection & open / openat / path */
	char dir_p[PATH_MAX], benign[PATH_MAX], link3[PATH_MAX], link9[PATH_MAX], prev[PATH_MAX], cur[PATH_MAX];
	snprintf(benign, sizeof benign, "%s/benign.txt", scratch);
	int bfd = open(benign, O_CREAT | O_WRONLY | O_TRUNC, 0600);
	assert(bfd >= 0 && write(bfd, "ok", 2) == 2 && close(bfd) == 0);
	snprintf(link3, sizeof link3, "%s/c0", scratch);
	for (int i = 0; i < 3; i++) {
		snprintf(cur, sizeof cur, "%s/c%d", scratch, i);
		if (i == 2) snprintf(prev, sizeof prev, "/dev/fd/1");
		else snprintf(prev, sizeof prev, "%s/c%d", scratch, i + 1);
		unlink(cur);
		assert(symlink(prev, cur) == 0);
	}
	snprintf(link9, sizeof link9, "%s/long0", scratch);
	for (int i = 0; i < 9; i++) {
		snprintf(cur, sizeof cur, "%s/long%d", scratch, i);
		if (i == 8) snprintf(prev, sizeof prev, "%s", benign);
		else snprintf(prev, sizeof prev, "%s/long%d", scratch, i + 1);
		unlink(cur);
		assert(symlink(prev, cur) == 0);
	}
	assert(guest_sys_opens_dev_fd("/dev/fd/1", AT_FDCWD, 0));
	assert(guest_sys_opens_dev_fd(link3, AT_FDCWD, 0));
	assert(guest_sys_opens_dev_fd(link9, AT_FDCWD, 0));
	assert(!guest_sys_opens_dev_fd(benign, AT_FDCWD, 0));
	assert(guest_sys_open(&gs, "/dev/fd/1", O_WRONLY, 0, &d1) == EACCES);
	assert(guest_sys_open(&gs, link3, O_WRONLY, 0, &d1) == EACCES);
	snprintf(dir_p, sizeof dir_p, "%s", scratch);
	uint64_t dfd = 0;
	assert(guest_sys_open(&gs, dir_p, O_RDONLY, 0, &dfd) == 0);
	assert(guest_sys_openat(&gs, dfd, "c0", O_RDONLY, 0, &d1) == EACCES);
	assert(guest_sys_openat(&gs, 99, "benign.txt", O_RDONLY, 0, &d1) == EBADF);
	assert(guest_sys_openat(&gs, dfd, "benign.txt", O_RDONLY, 0, &d1) == 0);
	assert(guest_sys_close(&gs, d1) == 0 && guest_sys_close(&gs, dfd) == 0);

	/* guest_sys_path */
	memcpy(win + a, "/dev/null", 10);
	char pbuf[64];
	assert(guest_sys_path(&gs, a, pbuf, sizeof pbuf) == 0 && strcmp(pbuf, "/dev/null") == 0);
	assert(guest_sys_path(&gs, a, pbuf, 4) == ENAMETOOLONG);
	assert(guest_sys_path(&gs, a + 4096, pbuf, sizeof pbuf) == EFAULT);

	/* kill / ioctl / fcntl gates */
	expect_die70(act_kill_nonposix, &gs, "kill nonposix");
	expect_die70(act_bad_fcntl, &gs, "bad fcntl");
	expect_die70(act_bad_ioctl, &gs, "bad ioctl");
	assert(guest_sys_kill(&gs, getpid(), 0, 1, "pc", 0x1000) == 0);
	assert(guest_sys_kill(&gs, 1, 1, 1, "pc", 0x1000) == EPERM);
	assert(guest_sys_kill(&gs, getpid(), 99, 1, "pc", 0x1000) == EINVAL);

	assert(gmem_fini() == 0);
	return 0;
}
EOF
mkdir -p "$OUT/scratch"
clang -arch arm64 -O2 -Wall -Wextra -Werror -fno-builtin -fno-stack-protector -ffreestanding -I"$MLDR" -c "$MLDR/gmem.c" -o "$OUT/gmem.o"
clang -O2 -Wall -Wextra -Werror -I"$MLDR" "$OUT/unit.c" "$MLDR/guest_sys.c" "$MLDR/winalloc.c" "$OUT/gmem.o" -o "$OUT/unit"
"$OUT/unit" "$OUT/scratch"
echo "  ok: guest_sys.{h,c} C unit suite passed at -O2"
# the stdio-dup check must be what refuses: without it, and with a version that refuses only writable maps, the unit dies at the named assert
stdio_mutant() { # NAME NEW_TEXT
	python3 -I - "$MLDR/guest_sys.c" "$OUT/gs_mut.c" "$2" <<'PY'
import sys
s = open(sys.argv[1]).read()
old = "if (shared && guest_sys_shares_stdio(gs, (uint64_t)(uint32_t)fd)) return EACCES;"
assert s.count(old) == 1
open(sys.argv[2], "w").write(s.replace(old, sys.argv[3]))
PY
	clang -O2 -Wall -Wextra -Werror -I"$MLDR" "$OUT/unit.c" "$OUT/gs_mut.c" "$MLDR/winalloc.c" "$OUT/gmem.o" -o "$OUT/unit_mut"
	local rc=0
	"$OUT/unit_mut" "$OUT/scratch" > "$OUT/unit_mut.out" 2>&1 || rc=$?
	[ "$rc" != 0 ] && grep -q '== EACCES' "$OUT/unit_mut.out" || fail "stdio mutant '$1' was not caught at the EACCES check (rc=$rc)"
	echo "  ok: mutant '$1' dies at: $(grep -o 'Assertion failed: ([^)]*' "$OUT/unit_mut.out" | head -1 | cut -c1-90)"
}
stdio_mutant "stdio shared-map check dropped" ""
stdio_mutant "only writable shared maps refused" "if (shared && (prot & 2) && guest_sys_shares_stdio(gs, (uint64_t)(uint32_t)fd)) return EACCES;"
# gmem_map and gmem_unmap are renamed for guest_sys.c and unit2.c only, so unit2 can fail the map after the fixed-map unmap, and make the unmap report an error after it unmapped
cat > "$OUT/unit2.c" <<'EOF'
#include "guest_sys.h"
#include "gmem.h"

#include <assert.h>
#include <errno.h>
#include <sys/mman.h>

#undef gmem_map
extern long gmem_map(uint64_t addr, uint64_t len, unsigned prot, unsigned flags, long fd, long off);
#undef gmem_unmap
extern long gmem_unmap(uint64_t addr, uint64_t len);
static int fail_map, late_einval;
long fake_gmem_unmap(uint64_t addr, uint64_t len)
{
	long r = gmem_unmap(addr, len);
	return late_einval && r == 0 ? -EINVAL : r; /* gmem.c returns a late host error raw, and a host EINVAL looks like its own refusal */
}
long fake_gmem_map(uint64_t addr, uint64_t len, unsigned prot, unsigned flags, long fd, long off)
{
	return fail_map ? -ENOMEM : gmem_map(addr, len, prot, flags, fd, off);
}

static uint8_t *win;
static struct { int n; long prot; } rec;
static void hook(uint64_t addr, uint64_t len) { (void)len; rec.n++; rec.prot = gmem_query((uint64_t)win + addr); }

int main(void)
{
	const uint64_t win_size = 16ull << 20;
	void *raw = mmap(NULL, win_size + GMEM_HOST_PAGE, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
	assert(raw != MAP_FAILED);
	win = (uint8_t *)(((uintptr_t)raw + GMEM_HOST_PAGE - 1) & ~(GMEM_HOST_PAGE - 1));
	assert(munmap(win, win_size) == 0 && gmem_init((uint64_t)win, win_size) == 0);
	struct guest_sys gs = { .win = win, .win_size = win_size, .use_gmem = true, .allow_shared_fixed = true, .invalidate = hook };
	assert(guest_sys_win_init(&gs, 0x100000, 0x800000) == 0);
	uint64_t a = 0;
	assert(guest_sys_mmap(&gs, 0x400000, 4096, 3, GS_MAP_FIXED | GS_MAP_PRIVATE | GS_MAP_ANON, -1, 0, &a) == 0);
	rec.n = 0;
	fail_map = 1;
	assert(guest_sys_mmap(&gs, 0x400000, 4096, 3, GS_MAP_FIXED | GS_MAP_PRIVATE | GS_MAP_ANON, -1, 0, &a) == ENOMEM);
	assert(rec.n == 1 && rec.prot < 0); /* the old page is gone, so the hook ran after the unmap although the new map failed */
	fail_map = 0; late_einval = 1; rec.n = 0;
	assert(guest_sys_mmap(&gs, 0x400000, 4096, 3, GS_MAP_FIXED | GS_MAP_PRIVATE | GS_MAP_ANON, -1, 0, &a) == 0);
	assert(rec.n == 1 && rec.prot == 3); /* an unmap that reported EINVAL after it unmapped must still invalidate */
	return 0;
}
EOF
clang -O2 -Wall -Wextra -Werror -I"$MLDR" -Dgmem_map=fake_gmem_map -Dgmem_unmap=fake_gmem_unmap "$OUT/unit2.c" "$MLDR/guest_sys.c" "$MLDR/winalloc.c" "$OUT/gmem.o" -o "$OUT/unit2"
"$OUT/unit2"
echo "  ok: the invalidate hook runs after a failed replacement map and after an unmap error that followed the unmap"

echo "== 2. tests/mldr/macos/regions.py unit tests"
python3 -I - "$HERE/regions.py" "$HERE/x86guest/regions.py" "$HERE/ppcguest/regions.py" "$OUT/reg" <<'PY'
import os, subprocess, sys

reg_py, x86_shim, ppc_shim, tmp = sys.argv[1:5]
os.makedirs(tmp, exist_ok=True)
filler = "\n".join(f"[0x{0x100000000 + i * 0x10000:016x}-0x{0x100000000 + i * 0x10000 + 0x4000:016x}) r--" for i in range(25)) + "\n"

cases = [
    ("x86_64", reg_py, [], 0x40000000000, "fex_host", 16,
     (0x00100000, 0x00104000), (0x100000000, 0x100008000),
     [(0x00100000, 0x00104000, "r-x"), (0x100000000, 0x100008000, "r-x"), (0x200000000, 0x200010000, "rw-"), (0x1f0000000, 0x1f0001000, "r--")],
     0x500000000),
    ("x86_64", x86_shim, [], 0x40000000000, "fex_host", 16,
     (0x00100000, 0x00104000), (0x100000000, 0x100008000),
     [(0x00100000, 0x00104000, "r-x"), (0x100000000, 0x100008000, "r-x")],
     0x500000000),
    ("i386", reg_py, ["i386"], 0x3000000000, "fex_host", 16,
     (0x00010000, 0x00014000), (0x90000000, 0x90004000),
     [(0x00010000, 0x00014000, "r-x"), (0x90000000, 0x90004000, "r-x"), (0xb0000000, 0xb0010000, "rw-"), (0x7f000000, 0x7f001000, "r--")],
     0x20000000),
    ("ppc", reg_py, ["ppc"], 0x3000000000, "ppcg_host", 8,
     (0x00010000, 0x00014000), (0x80000000, 0x80004000),
     [(0x00010000, 0x00014000, "r-x"), (0x80000000, 0x80004000, "r-x"), (0xeff00000, 0xf0000000, "rw-")],
     0x7f000000),
    ("ppc", ppc_shim, [], 0x3000000000, "ppcg_host", 8,
     (0x00010000, 0x00014000), (0x80000000, 0x80004000),
     [(0x00010000, 0x00014000, "r-x"), (0x80000000, 0x80004000, "r-x")],
     0x7f000000),
]

for idx, (arch, script, extra, w, prefix, hw, lib_s, exe_s, regs, foreign) in enumerate(cases):
    err_p = os.path.join(tmp, f"e{idx}.txt")
    reg_p = os.path.join(tmp, f"r{idx}.txt")
    lldb_p = os.path.join(tmp, f"l{idx}.txt")
    fmt = f"0x{{:0{hw}x}}"
    open(err_p, "w").write(
        f"{prefix}: window 0x{w:x}\n"
        f"{prefix}: span libsystem {fmt.format(lib_s[0])} {fmt.format(lib_s[1])}\n"
        f"{prefix}: span exe {fmt.format(exe_s[0])} {fmt.format(exe_s[1])}\n"
    )
    reg_txt = filler + "".join(f"[0x{w + a:016x}-0x{w + b:016x}) {p}\n" for a, b, p in regs)
    reg_txt += f"[0x{w + foreign:016x}-0x{w + foreign + 0x4000:016x}) ---\n"  # PROT_NONE hole allowed
    open(reg_p, "w").write(reg_txt)
    open(lldb_p, "w").write("[  0] 00000000-0000-0000-0000-000000000000 0x0000000180000000 /usr/lib/libSystem.B.dylib\n")
    r = subprocess.run(["python3", "-I", script, err_p, reg_p, lldb_p] + extra, capture_output=True, text=True)
    assert r.returncode == 0, f"{arch} ({script}) valid failed: {r.stderr}"

    # negative 1: foreign mapped region in window
    bad_r = os.path.join(tmp, f"br{idx}.txt")
    open(bad_r, "w").write(reg_txt + f"[0x{w + foreign:016x}-0x{w + foreign + 0x4000:016x}) rw-\n")
    r = subprocess.run(["python3", "-I", script, err_p, bad_r, lldb_p] + extra, capture_output=True, text=True)
    assert r.returncode != 0, f"{arch} ({script}) accepted foreign region"

    # negative 2: host module inside window
    bad_l = os.path.join(tmp, f"bl{idx}.txt")
    open(bad_l, "w").write(f"[  0] 00000000-0000-0000-0000-000000000000 0x{w + foreign:016x} /usr/lib/libSystem.B.dylib\n")
    r = subprocess.run(["python3", "-I", script, err_p, reg_p, bad_l] + extra, capture_output=True, text=True)
    assert r.returncode != 0, f"{arch} ({script}) accepted host module in window"

    # negative 3: libsystem text not readable
    bad_t = os.path.join(tmp, f"bt{idx}.txt")
    open(bad_t, "w").write(reg_txt.replace(f"[0x{w + lib_s[0]:016x}-0x{w + lib_s[1]:016x}) r-x", f"[0x{w + lib_s[0]:016x}-0x{w + lib_s[1]:016x}) ---"))
    r = subprocess.run(["python3", "-I", script, err_p, bad_t, lldb_p] + extra, capture_output=True, text=True)
    assert r.returncode != 0, f"{arch} ({script}) accepted unreadable libsystem text"

# unknown arch fails loud
r = subprocess.run(["python3", "-I", reg_py, os.path.join(tmp, "e0.txt"), os.path.join(tmp, "r0.txt"), os.path.join(tmp, "l0.txt"), "m68k"], capture_output=True, text=True)
assert r.returncode != 0, "unknown arch accepted"
print("  ok: regions.py and both wrappers passed valid + 3 negatives each across x86_64/i386/ppc")
PY

echo "== 3. Cross-harness single-mutation proof (one edit in guest_sys.c breaks both fex_host and ppcg_host)"
MUT_MLDR="$OUT/mut_mldr"
rm -rf "$MUT_MLDR"; mkdir -p "$MUT_MLDR"
cp "$MLDR"/*.c "$MLDR"/*.h "$MUT_MLDR/"
cp -R "$MLDR/host" "$MUT_MLDR/"
python3 -I - "$MUT_MLDR/guest_sys.c" <<'PY'
import sys
p = sys.argv[1]
s = open(p).read()
old = "\tif ((prot & 2) && (prot & 4)) return EACCES;\n"
assert s.count(old) == 1
open(p, "w").write(s.replace(old, "", 1))
PY

ran=0
if [ -n "${FEX_OUT:-}" ] && [ -d "$FEX_OUT/build" ]; then
	ran=$((ran + 1))
	env BUILD_ONLY=1 OUT="$FEX_OUT" HOST_OUT="$OUT/fex_host_base" MLDR_DIR="$MLDR" JOBS="${JOBS:-4}" "$REPO/src/startup/mldr/emu/fex/macos/run.sh" > "$OUT/fex_base.log" 2>&1 || { tail -20 "$OUT/fex_base.log"; exit 1; }
	env BUILD_ONLY=1 OUT="$FEX_OUT" HOST_OUT="$OUT/fex_host_mut" MLDR_DIR="$MUT_MLDR" JOBS="${JOBS:-4}" "$REPO/src/startup/mldr/emu/fex/macos/run.sh" > "$OUT/fex_mut.log" 2>&1 || { tail -20 "$OUT/fex_mut.log"; exit 1; }
	XL="$OUT/x86lib"; rm -rf "$XL"; mkdir -p "$XL/tbdb"
	"$LIBSYS_DIR/build.sh" "$LIBSYS_DIR" "$XL" x86_64 > /dev/null 2>&1
	sed 's/symbols: *\[/symbols:         [ _dyld_stub_bindX,/' "$LIBSYS_DIR/libSystem_x86_64.tbd" > "$XL/tbdb/libSystem.tbd"
	clang -arch x86_64 -O2 -fno-stack-protector -ffreestanding -fno-builtin -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -Wl,-bind_at_load -L"$XL/tbdb" -lSystem "$HERE/x86guest/neg.c" -o "$OUT/x86_neg"
	python3 -I - "$OUT/x86_neg" <<'PY'
import sys; p = sys.argv[1]; d = open(p, "rb").read()
open(p, "wb").write(d.replace(b"_dyld_stub_bindX", b"dyld_stub_binder"))
PY
	codesign -s - -f "$OUT/x86_neg" 2>/dev/null
	rc=0; perl -e 'alarm 25; exec @ARGV' "$OUT/fex_host_base/fex_host" --libsystem "$XL/libSystem.B.dylib" "$OUT/x86_neg" wx > /dev/null 2>"$OUT/fex_b.err" || rc=$?
	{ [ "$rc" = 13 ] && grep -q "wx: EACCES" "$OUT/fex_b.err"; } || fail "baseline fex_host wx failed: rc=$rc $(cat "$OUT/fex_b.err")"
	rc=0; perl -e 'alarm 25; exec @ARGV' "$OUT/fex_host_mut/fex_host" --libsystem "$XL/libSystem.B.dylib" "$OUT/x86_neg" wx > /dev/null 2>"$OUT/fex_m.err" || rc=$?
	[ "$rc" != 13 ] || fail "mutated guest_sys.c was NOT caught by fex_host wx!"
	echo "  ok: single guest_sys.c W+X mutation broke fex_host (base rc=13 -> mutant rc=$rc)"
else
	echo "  SKIP: FEX cross-harness mutation proof needs FEX_OUT"
fi

T=powerpc-apple-darwin8
if [ -n "${PPC_OUT:-}" ] && [ -x "$PPC_OUT/build/ppcg_host" ] && [ -x "$PPC_PREFIX/bin/$T-gcc" ]; then
	ran=$((ran + 1))
	PL="$OUT/ppclib"; rm -rf "$PL"; mkdir -p "$PL"
	"$PPC_PREFIX/bin/$T-as" -arch ppc -o "$PL/libsystem.o" "$HERE/ppcguest/libsystem_ppc.s"
	"$PPC_PREFIX/bin/$T-as" -arch ppc -o "$PL/libsystem_exit.o" "$HERE/ppcguest/libsystem_exit_ppc.s"
	"$PPC_PREFIX/bin/$T-ld" -arch ppc -macosx_version_min 10.6 -dylib -install_name /usr/lib/libSystem.B.dylib -o "$PL/libSystem.B.dylib" "$PL/libsystem.o" "$PL/libsystem_exit.o"
	"$PPC_PREFIX/bin/$T-as" -arch ppc -o "$OUT/ppc_crt.o" "$HERE/ppcguest/crt_ppc.s"
	"$PPC_PREFIX/bin/$T-gcc" -c -O2 -Wall -Werror -ffreestanding -fno-builtin -fno-stack-protector -I"$HERE/ppcguest" "$HERE/ppcguest/neg.c" -o "$OUT/ppc_neg.o"
	"$PPC_PREFIX/bin/$T-ld" -arch ppc -macosx_version_min 10.6 -e start -pagezero_size 0x4000 -o "$OUT/ppc_neg" "$OUT/ppc_crt.o" "$OUT/ppc_neg.o" "$PL/libSystem.B.dylib"
	rc=0; perl -e 'alarm 25; exec @ARGV' "$PPC_OUT/build/ppcg_host" --libsystem "$PL/libSystem.B.dylib" "$OUT/ppc_neg" wx > /dev/null 2>"$OUT/ppc_b.err" || rc=$?
	{ [ "$rc" = 13 ] && grep -q "wx: EACCES" "$OUT/ppc_b.err"; } || fail "baseline ppcg_host wx failed: rc=$rc $(cat "$OUT/ppc_b.err")"

	PPC_SRC="${DOLPHIN_PPC_SRC:-$PPC_OUT/dolphin-ppc}"
	env BUILD_ONLY=1 OUT="$OUT/mut_ppc" PPC_EXTRA_TARGETS=ppcg_host DOLPHIN_PPC_SRC="$PPC_SRC" PPCG_MLDR_DIR="$MUT_MLDR" JOBS="${JOBS:-4}" "$REPO/src/startup/mldr/emu/ppc/macos/run.sh" > "$OUT/ppc_mut.log" 2>&1 || { tail -20 "$OUT/ppc_mut.log"; exit 1; }
	rc=0; perl -e 'alarm 25; exec @ARGV' "$OUT/mut_ppc/build/ppcg_host" --libsystem "$PL/libSystem.B.dylib" "$OUT/ppc_neg" wx > /dev/null 2>"$OUT/ppc_m.err" || rc=$?
	[ "$rc" != 13 ] || fail "mutated guest_sys.c was NOT caught by ppcg_host wx!"
	echo "  ok: same single guest_sys.c W+X mutation broke ppcg_host (base rc=13 -> mutant rc=$rc)"
else
	echo "  SKIP: PPC cross-harness mutation proof needs PPC_OUT and PPC_PREFIX"
fi

[ "$ran" -gt 0 ] || echo "  note: unit tests passed; pass FEX_OUT and/or PPC_OUT+PPC_PREFIX for live cross-harness mutation proof"
echo "guest_sys OK"
