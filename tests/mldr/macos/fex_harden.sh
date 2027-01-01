#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Regression tests and mutation probes for guest_sys_path() bounds and fex_host /dev/fd path-syscall guards.
# Compatible with /bin/bash 3.2.57. Env: FEX_OUT, OUT, HOST_OUT.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
FEX_DIR="$REPO/src/startup/mldr/emu/fex/macos"
MLDR="$REPO/src/startup/mldr/macos"
FEX_OUT="${FEX_OUT:-$REPO/build-macos/fex}"
OUT="${OUT:-$REPO/build-macos/tests/fex_harden}"
HOST_OUT="${HOST_OUT:-$OUT/host}"
[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
mkdir -p "$OUT/scratch" "$HOST_OUT"
MUT_ROOT="$OUT/mut_work"
trap 'rm -rf "$MUT_ROOT"' EXIT
fail() { echo "FAIL: $*"; exit 4; }

B="$FEX_OUT/build"
if [ ! -f "$B/FEXCore/Source/libFEXCore.a" ]; then
	BUILD_ONLY=1 OUT="$FEX_OUT" HOST_OUT="$HOST_OUT" "$FEX_DIR/run.sh"
fi
FLAGS="$(ninja -C "$B" -t commands FEXCore | grep 'Interface/Core/Core.cpp$' | sed -e 's|^[^ ]* ||' -e 's| -MD .*||' || true)"
[ -n "$FLAGS" ] || fail "cannot read FEXCore compile flags from $B"
LIBS="$(find "$B" -name '*.a' ! -name 'libJemallocLibs.a' | sort | tr '\n' ' ')"

build_mldr() { # MLDR_DIR OUT_OBJ_DIR
	local mdir="$1" odir="$2" f
	mkdir -p "$odir"
	for f in macho_map gmem binder; do
		clang -arch arm64 -O2 -Wall -Wextra -Werror -fno-builtin -fno-stack-protector -ffreestanding \
			-I"$mdir" -I"$REPO/src/startup/mldr" -c "$mdir/$f.c" -o "$odir/$f.o"
	done
	clang -arch arm64 -O2 -Wall -Wextra -Werror -I"$mdir" -c "$mdir/guest_sys.c" -o "$odir/guest_sys.o"
}

build_host() { # MLDR_DIR HOST_SRC OUT_OBJ_DIR OUT_BIN [REUSE_OBJS]
	local mdir="$1" hsrc="$2" odir="$3" hbin="$4" reuse="${5:-0}"
	if [ "$reuse" != 1 ]; then
		build_mldr "$mdir" "$odir" || return 1
	fi
	# shellcheck disable=SC2086
	eval c++ "$FLAGS" -I'"$FEX_DIR"' -I'"$mdir"' -Wno-unused-parameter -fno-color-diagnostics \
		-o '"$hbin"' '"$hsrc"' '"$odir/macho_map.o"' '"$odir/gmem.o"' \
		'"$odir/binder.o"' '"$odir/guest_sys.o"' $LIBS 2>"$hbin.log" || { tail -30 "$hbin.log"; return 1; }
	codesign -s - -f "$hbin" 2>/dev/null
}

echo "== 1. build fex_host (cached FEX_OUT read-only)"
HOST="$HOST_OUT/fex_host"
build_host "$MLDR" "$FEX_DIR/fex_host.cpp" "$HOST_OUT" "$HOST" || fail "fex_host build failed"

echo "== 2. guest_sys_path() window-boundary C unit test (-O2)"
cat > "$OUT/path_unit.c" <<'EOF'
#include "guest_sys.h"
#include "gmem.h"

#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

static void die_test(const char *fmt, ...)
{
	(void)fmt;
	_exit(70);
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

int main(void)
{
	const uint64_t win_size = 16ull << 20;
	uint8_t *win = setup_window(win_size);
	struct guest_sys gs = {
		.win = win,
		.win_size = win_size,
		.use_gmem = true,
		.allow_shared_fixed = true,
		.mmap_next = 0x100000,
		.mmap_hi = 0x800000,
		.die_fn = die_test,
	};
	char buf[64];
	/* NULL, at window end, and uint64_t wraparound must return EFAULT (never die/abort). */
	assert(guest_sys_path(&gs, 0, buf, sizeof buf) == EFAULT);
	assert(guest_sys_path(&gs, win_size, buf, sizeof buf) == EFAULT);
	assert(guest_sys_path(&gs, UINT64_MAX - 2, buf, sizeof buf) == EFAULT);
	assert(guest_sys_path(&gs, UINT64_MAX, buf, sizeof buf) == EFAULT);

	/* Map the last host page and fill the final byte with non-NUL so i=1 walks past win_size. */
	assert(gmem_map((uint64_t)win + win_size - GMEM_HOST_PAGE, GMEM_HOST_PAGE,
	                GMEM_PROT_READ | GMEM_PROT_WRITE, GMEM_MAP_PRIVATE | GMEM_MAP_ANON, -1, 0) >= 0);
	win[win_size - 1] = 'a';
	assert(guest_sys_path(&gs, win_size - 1, buf, sizeof buf) == EFAULT);
	win[win_size - 1] = 0;
	assert(guest_sys_path(&gs, win_size - 1, buf, sizeof buf) == 0 && buf[0] == 0);

	/* /dev/fd bypass checks: bare /dev/fd, trailing slash, open dirfd/ and subpaths, and /dev/./fd/... */
	int dfd = open("/tmp", O_RDONLY);
	assert(dfd >= 0);
	char p1[64], p2[64], p3[64];
	snprintf(p1, sizeof p1, "/dev/fd/%d/", dfd);
	snprintf(p2, sizeof p2, "/dev/fd/%d/nonexistent", dfd);
	snprintf(p3, sizeof p3, "/dev/./fd/%d/a/b", dfd);
	assert(guest_sys_opens_dev_fd("/dev/fd", AT_FDCWD, 0));
	assert(guest_sys_opens_dev_fd("/dev/fd/", AT_FDCWD, 0));
	assert(guest_sys_opens_dev_fd(p1, AT_FDCWD, 0));
	assert(guest_sys_opens_dev_fd(p2, AT_FDCWD, 0));
	assert(guest_sys_opens_dev_fd(p3, AT_FDCWD, 0));
	assert(!guest_sys_opens_dev_fd("/dev/null", AT_FDCWD, 0));
	assert(!guest_sys_opens_dev_fd("/dev/fd0", AT_FDCWD, 0));
	close(dfd);

	assert(gmem_fini() == 0);
	return 0;
}
EOF
clang -arch arm64 -O2 -Wall -Wextra -Werror -I"$MLDR" "$OUT/path_unit.c" "$MLDR/guest_sys.c" "$HOST_OUT/gmem.o" -o "$OUT/path_unit"
"$OUT/path_unit"
echo "  ok: guest_sys_path() window bounds and guest_sys_opens_dev_fd() bypass checks passed"

echo "== 3. build freestanding x86_64 Mach-O probe guest"
cat > "$OUT/guest.c" <<'EOF'
#include <stdint.h>

static int64_t bsd_call(uint64_t nr, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t *out_err)
{
	uint64_t ret = nr | (2ull << 24);
	uint8_t cf = 0;
	register uint64_t r10 __asm__("r10") = 0;
	__asm__ volatile(
		"syscall\n\t"
		"setc %1\n\t"
		: "+a"(ret), "=q"(cf)
		: "D"(a0), "S"(a1), "d"(a2), "r"(r10)
		: "rcx", "r11", "memory");
	*out_err = cf;
	return (int64_t)ret;
}

static int streq(const char *a, const char *b)
{
	while (*a && *a == *b) { a++; b++; }
	return *a == *b;
}

static uint64_t call_nr(const char *op, const char *p1, const char *p2)
{
	uint8_t st[256];
	uint8_t buf[128];
	uint64_t cf = 0;
	int64_t r = 0;
	uint64_t g1 = (uint64_t)(uintptr_t)p1;
	uint64_t g2 = (uint64_t)(uintptr_t)p2;
	if (streq(op, "fault_stat_null")) r = bsd_call(338, 0, (uint64_t)(uintptr_t)st, 0, &cf);
	else if (streq(op, "fault_stat_oob")) r = bsd_call(338, 1ull << 36, (uint64_t)(uintptr_t)st, 0, &cf);
	else if (streq(op, "fault_stat_wrap")) r = bsd_call(338, 0xfffffffffffffffeull, (uint64_t)(uintptr_t)st, 0, &cf);
	else if (streq(op, "fault_lstat_oob")) r = bsd_call(340, 1ull << 36, (uint64_t)(uintptr_t)st, 0, &cf);
	else if (streq(op, "fault_unlink_oob")) r = bsd_call(10, 1ull << 36, 0, 0, &cf);
	else if (streq(op, "fault_unlink_wrap")) r = bsd_call(10, 0xffffffffffffffffull, 0, 0, &cf);
	else if (streq(op, "fault_utimes_oob")) r = bsd_call(138, 1ull << 36, 0, 0, &cf);
	else if (streq(op, "fault_utimes_wrap")) r = bsd_call(138, 0xfffffffffffffff0ull, 0, 0, &cf);
	else if (streq(op, "fault_rename_src")) r = bsd_call(128, 1ull << 36, g1, 0, &cf);
	else if (streq(op, "fault_rename_dst")) r = bsd_call(128, g1, 0xfffffffffffffffeull, 0, &cf);
	else if (streq(op, "fault_mkdir_oob")) r = bsd_call(136, 1ull << 36, 0700, 0, &cf);
	else if (streq(op, "fault_rmdir_oob")) r = bsd_call(137, 1ull << 36, 0, 0, &cf);
	else if (streq(op, "fault_readlink_buf")) r = bsd_call(58, g1, 1ull << 36, 64, &cf);
	else if (streq(op, "fault_readlink_oob")) r = bsd_call(58, 1ull << 36, (uint64_t)(uintptr_t)buf, sizeof buf, &cf);
	else if (streq(op, "fault_access_oob")) r = bsd_call(33, 1ull << 36, 0, 0, &cf);
	else if (streq(op, "fault_chdir_oob")) r = bsd_call(12, 1ull << 36, 0, 0, &cf);
	else if (streq(op, "stat")) r = bsd_call(338, g1, (uint64_t)(uintptr_t)st, 0, &cf);
	else if (streq(op, "lstat")) r = bsd_call(340, g1, (uint64_t)(uintptr_t)st, 0, &cf);
	else if (streq(op, "utimes")) r = bsd_call(138, g1, 0, 0, &cf);
	else if (streq(op, "unlink")) r = bsd_call(10, g1, 0, 0, &cf);
	else if (streq(op, "mkdir")) r = bsd_call(136, g1, 0700, 0, &cf);
	else if (streq(op, "rmdir")) r = bsd_call(137, g1, 0, 0, &cf);
	else if (streq(op, "readlink")) r = bsd_call(58, g1, (uint64_t)(uintptr_t)buf, sizeof buf, &cf);
	else if (streq(op, "access")) r = bsd_call(33, g1, 0, 0, &cf);
	else if (streq(op, "chdir")) r = bsd_call(12, g1, 0, 0, &cf);
	else if (streq(op, "rename")) r = bsd_call(128, g1, g2, 0, &cf);
	else if (streq(op, "open")) r = bsd_call(5, g1, 0, 0, &cf);
	else if (streq(op, "openat")) r = bsd_call(463, (uint64_t)-2, g1, 0, &cf);
	else return 99;
	return cf ? (uint64_t)r : 0;
}

int main(int argc, char **argv)
{
	if (argc < 2) return 98;
	if (streq(argv[1], "cwd")) { /* cwd OP ...: run OP from the working directory /dev/fd */
		uint64_t cf = 0;
		bsd_call(12, (uint64_t)(uintptr_t)"/dev/fd", 0, 0, &cf);
		if (cf) return 97;
		argv++;
		argc--;
	}
	const char *p1 = argc >= 3 ? argv[2] : "";
	const char *p2 = argc >= 4 ? argv[3] : "";
	return (int)call_nr(argv[1], p1, p2);
}
EOF
clang -arch x86_64 -O2 -fno-stack-protector -ffreestanding -fno-builtin -nostdlib -static \
	-Wl,-e,_main -o "$OUT/guest" "$OUT/guest.c"
codesign -s - -f "$OUT/guest" 2>/dev/null

SCR="$OUT/scratch"
TARGET="$SCR/target.txt"
printf 'ok\n' > "$TARGET"
DEVFD_LINK="$SCR/link_dev_fd"
rm -f "$DEVFD_LINK"
ln -s /dev/fd/0 "$DEVFD_LINK"
BENIGN_LINK="$SCR/link_benign"
rm -f "$BENIGN_LINK"
ln -s "$TARGET" "$BENIGN_LINK"
REN_A="$SCR/ren_a"
REN_B="$SCR/ren_b"
rm -f "$REN_A" "$REN_B"
printf 'r\n' > "$REN_A"

run_case() { # BIN EXPECT_RC OP [P1] [P2]
	local bin="$1" want="$2" op="$3"
	shift 3
	local rc=0
	perl -e 'alarm 20; exec @ARGV' "$bin" "$OUT/guest" "$op" ${1+"$@"} < "$TARGET" >"$OUT/case.out" 2>"$OUT/case.err" || rc=$?
	[ "$rc" = "$want" ] || fail "$op (${*:-}): got rc=$rc want $want: $(tail -5 "$OUT/case.err")"
}

echo "== 4. verify EFAULT on out-of-window / NULL / wraparound path pointers"
for op in fault_stat_null fault_stat_oob fault_stat_wrap fault_lstat_oob \
          fault_unlink_oob fault_unlink_wrap fault_utimes_oob fault_utimes_wrap \
          fault_mkdir_oob fault_rmdir_oob fault_readlink_oob fault_access_oob fault_chdir_oob; do
	run_case "$HOST" 14 "$op"
done
run_case "$HOST" 14 fault_rename_src "$TARGET"
run_case "$HOST" 14 fault_rename_dst "$TARGET"
echo "  ok: all 15 bad-pointer path syscalls returned EFAULT (14) without aborting"

echo "== 5. verify /dev/fd rejection (EACCES=13) and benign paths"
for op in utimes unlink stat lstat mkdir rmdir readlink access chdir; do
	run_case "$HOST" 13 "$op" /dev/fd/0
done
run_case "$HOST" 13 rename /dev/fd/0 "$TARGET"
run_case "$HOST" 13 rename "$TARGET" /dev/fd/0
for op in utimes stat lstat readlink access; do
	run_case "$HOST" 13 "$op" "$DEVFD_LINK"
done
run_case "$HOST" 13 rename "$DEVFD_LINK" "$TARGET"
run_case "$HOST" 13 rename "$TARGET" "$DEVFD_LINK"
for op in stat lstat utimes access; do
	run_case "$HOST" 13 "$op" /dev/fd
	run_case "$HOST" 13 "$op" /dev/fd/
done
# With fd 0 bound to directory $SCR, /dev/fd/0/ and /dev/fd/0/target.txt must also return EACCES (13).
for op in stat lstat utimes access; do
	for p in /dev/fd/0/ /dev/fd/0/target.txt; do
		rc=0
		perl -e 'alarm 20; exec @ARGV' "$HOST" "$OUT/guest" "$op" "$p" < "$SCR" >"$OUT/case.out" 2>"$OUT/case.err" || rc=$?
		[ "$rc" = 13 ] || fail "$op ($p): got rc=$rc want 13: $(tail -5 "$OUT/case.err")"
	done
done
# benign operations still work
for op in stat lstat utimes access; do
	run_case "$HOST" 0 "$op" "$TARGET"
done
run_case "$HOST" 0 readlink "$BENIGN_LINK"
run_case "$HOST" 0 rename "$REN_A" "$REN_B"
[ -f "$REN_B" ] && [ ! -e "$REN_A" ] || fail "benign rename did not move file"
echo "  ok: /dev/fd, /dev/fd/, /dev/fd/0, /dev/fd/0/, /dev/fd/0/target.txt, and symlink->/dev/fd/0 rejected with EACCES (13); benign paths succeeded"

DEVFD_DIR="$SCR/link_devfd_dir"
rm -f "$DEVFD_DIR"
ln -s /dev/fd "$DEVFD_DIR"
dir_case() { # BIN EXPECT_RC ARGS...: run_case with a directory as descriptor 0
	local bin="$1" want="$2" rc=0
	shift 2
	perl -e 'alarm 20; exec @ARGV' "$bin" "$OUT/guest" "$@" < "$SCR" >"$OUT/case.out" 2>"$OUT/case.err" || rc=$?
	[ "$rc" = "$want" ] || fail "$*: got rc=$rc want $want: $(tail -5 "$OUT/case.err")"
}
echo "== chdir: /dev/fd itself, nothing below it, and no bare name from there"
for p in /dev/fd /dev/fd/ /dev/./fd "$DEVFD_DIR"; do dir_case "$HOST" 0 chdir "$p"; done
dir_case "$HOST" 0 cwd chdir .
for p in /dev/fd/0 /dev/fd/0/ /dev/fd/0/. "$DEVFD_DIR/0" "$DEVFD_LINK"; do dir_case "$HOST" 13 chdir "$p"; done
dir_case "$HOST" 13 cwd chdir 0
dir_case "$HOST" 2 chdir "$SCR/missing" # the errno of macOS's own refusal arrives too: ENOENT, ENOTDIR
dir_case "$HOST" 20 chdir "$TARGET"
for op in open openat access unlink rmdir mkdir stat lstat readlink utimes; do dir_case "$HOST" 13 cwd "$op" 0; done
dir_case "$HOST" 13 cwd rename 0 "$SCR/moved"
dir_case "$HOST" 13 cwd rename "$TARGET" moved
echo "  ok: chdir enters /dev/fd by any of its names; below it and for bare names there, EACCES (13)"

echo "== 6. mutation probes"
rm -rf "$MUT_ROOT"
mkdir -p "$MUT_ROOT"

mutate_file() { # SRC DST OLD NEW
	python3 -I - "$1" "$2" "$3" "$4" <<'PY'
import pathlib, sys
src, dst, old, new = sys.argv[1:5]
s = pathlib.Path(src).read_text()
assert s.count(old) == 1, f"anchor matched {s.count(old)} times: {old!r}"
pathlib.Path(dst).write_text(s.replace(old, new, 1))
PY
}

# Mutation A: remove guest_sys_in_window check in guest_sys_path()
MA_MLDR="$MUT_ROOT/mut_in_window_mldr"
MA_OBJ="$MUT_ROOT/mut_in_window_obj"
mkdir -p "$MA_MLDR"
cp "$MLDR"/*.c "$MLDR"/*.h "$MA_MLDR/"
cp -R "$MLDR/host" "$MA_MLDR/host"
cp -R "$MLDR/libsystem" "$MA_MLDR/" # guest_sys.c includes the rule from it
mutate_file "$MLDR/guest_sys.c" "$MA_MLDR/guest_sys.c" \
	'if (i > UINT64_MAX - g || !guest_sys_in_window(gs, g + i, 1)) return EFAULT;' \
	'/* mutated */'
build_host "$MA_MLDR" "$FEX_DIR/fex_host.cpp" "$MA_OBJ" "$MUT_ROOT/fex_host_in_window" || fail "mutation no_in_window build failed"
rc=0
perl -e 'alarm 20; exec @ARGV' "$MUT_ROOT/fex_host_in_window" "$OUT/guest" fault_stat_oob < "$TARGET" >"$OUT/m.out" 2>"$OUT/m.err" || rc=$?
{ [ "$rc" = 70 ] && grep -q 'outside the guest window' "$OUT/m.err"; } || fail "mutation no_in_window did not hit outside-window abort (got rc=$rc): $(tail -5 "$OUT/m.err")"
echo "  ok: mutation 'no_in_window' caught (fault_stat_oob rc=$rc)"

# Mutation B: revert guest_sys_opens_dev_fd() to dir-only strcmp("/dev/fd") (misses /dev/fd and /dev/fd/0/)
MB_MLDR="$MUT_ROOT/mut_dir_prefix_mldr"
MB_OBJ="$MUT_ROOT/mut_dir_prefix_obj"
mkdir -p "$MB_MLDR"
cp "$MLDR"/*.c "$MLDR"/*.h "$MB_MLDR/"
cp -R "$MLDR/host" "$MB_MLDR/host"
cp -R "$MLDR/libsystem" "$MB_MLDR/" # guest_sys.c includes the rule from it
mutate_file "$MLDR/guest_sys.c" "$MB_MLDR/guest_sys.c" \
	'	for (size_t plen = n; plen > 0;) {
		snprintf(pre, sizeof pre, "%.*s", (int)plen, path);
		if (fstatat(dirfd, pre, &st, 0) == 0 && st.st_dev == devfd.st_dev && st.st_ino == devfd.st_ino) return true;
		while (plen > 0 && path[plen - 1] == '\''/'\'') plen--;
		while (plen > 0 && path[plen - 1] != '\''/'\'') plen--;
	}' \
	'	char res[PATH_MAX];
	const char *last = strrchr(path, '\''/'\'');
	snprintf(pre, sizeof pre, "%.*s", last && last != path ? (int)(last - path) : 1, last ? path : ".");
	if (realpath(pre, res) && strcmp(res, "/dev/fd") == 0) return true;'
build_host "$MB_MLDR" "$FEX_DIR/fex_host.cpp" "$MB_OBJ" "$MUT_ROOT/fex_host_dir_prefix" || fail "mutation devfd_dir_prefix build failed"
for p in /dev/fd /dev/fd/0/; do
	rc=0
	perl -e 'alarm 20; exec @ARGV' "$MUT_ROOT/fex_host_dir_prefix" "$OUT/guest" stat "$p" < "$SCR" >"$OUT/m.out" 2>"$OUT/m.err" || rc=$?
	{ [ "$rc" != 13 ] && [ "$rc" != 70 ] && [ "$rc" -lt 126 ]; } || fail "mutation devfd_dir_prefix ($p) was NOT cleanly caught (rc=$rc)"
	echo "  ok: mutation 'devfd_dir_prefix' caught (stat $p rc=$rc)"
done

# The chdir guard removed (macOS then answers ENOTDIR for a directory descriptor), and as it was before (no way into
# /dev/fd itself): each turns one row red
chdir_mut() { # NAME OLD NEW EXPECT_RC ARGS...
	local name="$1" old="$2" new="$3" want="$4" mdir="$MUT_ROOT/mut_$1"
	shift 4
	mkdir -p "$mdir"
	cp "$MLDR"/*.c "$MLDR"/*.h "$mdir/"
	cp -R "$MLDR/host" "$mdir/host"
	cp -R "$MLDR/libsystem" "$mdir/" # guest_sys.c includes the rule from it
	mutate_file "$MLDR/guest_sys.c" "$mdir/guest_sys.c" "$old" "$new"
	build_host "$mdir" "$FEX_DIR/fex_host.cpp" "$mdir/obj" "$mdir/fex_host" || fail "mutation $name build failed"
	dir_case "$mdir/fex_host" "$want" "$@"
	echo "  ok: mutation '$name' caught ($* rc=$want)"
}
chdir_mut chdir_unguarded 'if (!itself && guest_sys_opens_dev_fd(path, AT_FDCWD, 0)) return EACCES;' '(void)itself;' 20 cwd chdir 0
chdir_mut chdir_errno_lost 'return chdir(path) != 0 ? errno : 0;' '(void)!chdir(path); return 0;' 0 chdir "$SCR/missing"
chdir_mut chdir_never_devfd 'if (!itself && guest_sys_opens_dev_fd' '(void)itself; if (guest_sys_opens_dev_fd' 13 chdir /dev/fd

# Mutations C-H: remove guest_sys_opens_dev_fd checks in fex_host.cpp (reuse $HOST_OUT/*.o)
check_fex_mut() { # NAME OLD NEW OP P1 [P2]
	local name="$1" old="$2" new="$3" op="$4"
	shift 4
	local mdir="$MUT_ROOT/mut_$name"
	mkdir -p "$mdir"
	mutate_file "$FEX_DIR/fex_host.cpp" "$mdir/fex_host.cpp" "$old" "$new"
	build_host "$MLDR" "$mdir/fex_host.cpp" "$HOST_OUT" "$mdir/fex_host" 1 || fail "mutation $name build failed"
	local rc=0
	perl -e 'alarm 20; exec @ARGV' "$mdir/fex_host" "$OUT/guest" "$op" ${1+"$@"} < "$TARGET" >"$OUT/m.out" 2>"$OUT/m.err" || rc=$?
	{ [ "$rc" != 13 ] && [ "$rc" != 70 ] && [ "$rc" -lt 126 ]; } || fail "mutation $name was NOT cleanly caught (rc=$rc)"
	echo "  ok: mutation '$name' caught ($op rc=$rc)"
}

check_fex_mut devfd_utimes \
	'      if ((err = guest_sys_vpath(&g_sys, a0, GS_PATH_FOLLOW, path, sizeof path))) break;
      if (guest_sys_opens_dev_fd(path, AT_FDCWD, 0)) { err = EACCES; break; }' \
	'      if ((err = guest_sys_vpath(&g_sys, a0, GS_PATH_FOLLOW, path, sizeof path))) break;' \
	utimes /dev/fd/0

check_fex_mut devfd_stat \
	'    if (guest_sys_opens_dev_fd(path, AT_FDCWD, 0)) { err = EACCES; break; }
    if ((nr == kSysStat ? stat(path, &st) : lstat(path, &st)) != 0)' \
	'    if ((nr == kSysStat ? stat(path, &st) : lstat(path, &st)) != 0)' \
	stat /dev/fd/0

check_fex_mut devfd_rename_dst \
	'if (guest_sys_opens_dev_fd(from, AT_FDCWD, 0) || guest_sys_opens_dev_fd(to, AT_FDCWD, 0)) { err = EACCES; break; }' \
	'if (guest_sys_opens_dev_fd(from, AT_FDCWD, 0)) { err = EACCES; break; }' \
	rename "$TARGET" /dev/fd/0

check_fex_mut devfd_access \
	'    if (guest_sys_opens_dev_fd(path, AT_FDCWD, 0)) { err = EACCES; break; }
    const int r = nr == kSysUnlink' \
	'    const int r = nr == kSysUnlink' \
	access /dev/fd/0

check_fex_mut devfd_mkdir \
	'    if (guest_sys_opens_dev_fd(path, AT_FDCWD, 0)) { err = EACCES; break; }
    if (mkdir(path, static_cast<mode_t>(a1)) != 0)' \
	'    if (mkdir(path, static_cast<mode_t>(a1)) != 0)' \
	mkdir /dev/fd/0

check_fex_mut devfd_readlink \
	'    if (guest_sys_opens_dev_fd(path, AT_FDCWD, 0)) { err = EACCES; break; }
    if (!a2)' \
	'    if (!a2)' \
	readlink /dev/fd/0

echo "== 7. readlink() into a buffer outside the window"
run_case "$HOST" 14 fault_readlink_buf "$BENIGN_LINK"
mkdir -p "$MUT_ROOT/mut_readlink_buf"
mutate_file "$FEX_DIR/fex_host.cpp" "$MUT_ROOT/mut_readlink_buf/fex_host.cpp" \
	'n = readlink(path, nullptr, 0);
    } else if (!a1 || !in_window(a1, a2) || ' \
	'n = readlink(path, nullptr, 0);
    } else if (!a1 || '
build_host "$MLDR" "$MUT_ROOT/mut_readlink_buf/fex_host.cpp" "$HOST_OUT" "$MUT_ROOT/fex_host_readlink_buf" 1 || fail "mutation readlink_buf build failed"
run_case "$MUT_ROOT/fex_host_readlink_buf" 70 fault_readlink_buf "$BENIGN_LINK"
echo "  ok: EFAULT (14); mutation 'readlink_no_window_check' aborts the host instead (70)"

echo "== 8. a load command count that runs past sizeofcmds"
python3 -I - "$FEX_DIR/mkguest.py" "$OUT" <<'PY'
import pathlib, struct, sys
ns = {}
exec(pathlib.Path(sys.argv[1]).read_text().rsplit("\nmain()", 1)[0], ns)
for fmt in ("i386", "x86_64"):
    img = bytearray(ns["build_macho"](fmt, "hello"))
    struct.pack_into("<I", img, 16, struct.unpack_from("<I", img, 16)[0] + 1)
    pathlib.Path(sys.argv[2], f"ncmds_{fmt}.bin").write_bytes(img)
PY
# The mapper refuses such a file first; only a mapper without that check shows fex_host's own.
TM="$MUT_ROOT/trusting_mapper"
mkdir -p "$TM"
cp "$MLDR"/*.c "$MLDR"/*.h "$TM/"
cp -R "$MLDR/host" "$TM/host"
cp -R "$MLDR/libsystem" "$TM/" # guest_sys.c includes the rule from it
mutate_file "$MLDR/macho_map.c" "$TM/macho_map.c" \
	'if ((uint64_t)(end - p) < sizeof(struct lc)) macho_die("truncated load command");' \
	'if ((uint64_t)(end - p) < sizeof(struct lc)) break;'
build_host "$TM" "$FEX_DIR/fex_host.cpp" "$MUT_ROOT/trusting_obj" "$MUT_ROOT/fex_host_trusting" || fail "trusting mapper build failed"
load() { # BIN FMT WANT_MESSAGE
	local rc=0
	perl -e 'alarm 20; exec @ARGV' "$1" --mode "$2" "$OUT/ncmds_$2.bin" >"$OUT/m.out" 2>"$OUT/m.err" || rc=$?
	{ [ "$rc" = 70 ] && grep -qE "^(fex_host|launcher): .*$3" "$OUT/m.err"; } || fail "ncmds $2: rc=$rc, want '$3': $(tail -3 "$OUT/m.err")"
}
for fmt in i386 x86_64; do
	load "$HOST" "$fmt" 'truncated load command'
	load "$MUT_ROOT/fex_host_trusting" "$fmt" 'truncated Mach-O load command'
done
# both widths carry the line: drop it from each
mkdir -p "$MUT_ROOT/mut_lc_room"
python3 -I - "$FEX_DIR/fex_host.cpp" "$MUT_ROOT/mut_lc_room/fex_host.cpp" <<'PY'
import pathlib, sys
s = pathlib.Path(sys.argv[1]).read_text()
old = 'if (sizeofcmds - off < 8) die("truncated Mach-O load command");'
assert s.count(old) == 2, f"anchor matched {s.count(old)} times"
pathlib.Path(sys.argv[2]).write_text(s.replace(old, ""))
PY
build_host "$TM" "$MUT_ROOT/mut_lc_room/fex_host.cpp" "$MUT_ROOT/trusting_obj" "$MUT_ROOT/fex_host_lc_room" 1 || fail "mutation lc_room build failed"
for fmt in i386 x86_64; do
	load "$MUT_ROOT/fex_host_lc_room" "$fmt" 'bad Mach-O cmdsize'
done
echo "  ok: refused by the mapper and, behind a trusting one, by fex_host; mutation 'lc_room_unchecked' caught"
echo "fex_harden OK"
