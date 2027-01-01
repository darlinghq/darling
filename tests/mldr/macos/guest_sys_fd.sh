#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# guest_sys.c fd policy: /dev/fd under other names and past PATH_MAX, and the direction of a dup of a stdio fd. Env: OUT.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
MLDR="$REPO/src/startup/mldr/macos"
OUT="${OUT:-$REPO/build-macos/tests/guest_sys_fd}"
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
[ ${#OUT} -le 180 ] || { echo "FAIL: OUT is too long, set a shorter one"; exit 2; }
fail() { echo "FAIL: $*"; exit 4; }
. "$MLDR/host/host_arch.sh"
trap 'chmod -R u+rwx "$OUT/deep" 2> /dev/null; rm -rf "$OUT/deep"' EXIT # paths past PATH_MAX upset other tools

cat > "$OUT/unit.c" <<'EOF'
#include "guest_sys.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "check failed, line %d: %s\n", __LINE__, #c); exit(1); } } while (0)

static void die_test(const char *fmt, ...) { (void)fmt; _exit(70); }

static struct guest_sys gs = {.die_fn = die_test};

/* The kernel opens the name, so only the policy can refuse it. */
static int refused(uint64_t dirfd, const char *path)
{
	const int at = dirfd == (uint64_t)AT_FDCWD ? AT_FDCWD : (int)dirfd;
	int real = openat(at, path, O_RDONLY), flags = O_RDONLY;
	if (real < 0) real = openat(at, path, flags = O_WRONLY); /* stdout and stderr */
	uint64_t r = 0;
	if (real < 0 || close(real) != 0) return 0;
	return (at == AT_FDCWD ? guest_sys_open(&gs, path, flags, 0, &r) : guest_sys_openat(&gs, dirfd, path, flags, 0, &r)) == EACCES;
}

static int opens(const char *path)
{
	uint64_t r = 0;
	return guest_sys_open(&gs, path, O_RDONLY, 0, &r) == 0 && close((int)r) == 0;
}

static void touch(const char *name)
{
	const int fd = open(name, O_CREAT | O_WRONLY, 0600);
	CHECK(fd >= 0 && close(fd) == 0);
}

int main(int argc, char **argv)
{
	CHECK(argc == 2 && chdir(argv[1]) == 0);
	char seg[201], up[512] = "", path[2048], seg4[900], seg3[700];
	memset(seg, 'd', 200);
	seg[200] = 0;
	snprintf(seg3, sizeof seg3, "%s/%s/%s", seg, seg, seg);
	snprintf(seg4, sizeof seg4, "%s/%s", seg3, seg);
	for (int i = 0; i < 40; i++) strcat(up, "../");
	strcat(up, "dev/fd/0");

	uint64_t ret = 0;
	int p[2];
	CHECK(pipe(p) == 0 && guest_sys_own_fd(&gs, p[0], &ret) == 0);
	/* a descriptor that is no directory gets the kernel's errno, not the policy's */
	CHECK(guest_sys_openat(&gs, (uint64_t)p[0], "x", O_RDONLY, 0, &ret) != EACCES);
	touch("file");
	const int f = open("file", O_RDONLY);
	CHECK(f >= 0 && guest_sys_own_fd(&gs, f, &ret) == 0);
	CHECK(guest_sys_openat(&gs, (uint64_t)f, "x", O_RDONLY, 0, &ret) == ENOTDIR);
	CHECK(!guest_sys_opens_dev_fd("x", AT_FDCWD, 0));
	const int devdir = open("/dev/fd", O_RDONLY);
	CHECK(devdir >= 0 && guest_sys_own_fd(&gs, devdir, &ret) == 0);
	CHECK(refused((uint64_t)devdir, "0"));
	CHECK(chdir("/dev/fd") == 0 && refused((uint64_t)AT_FDCWD, "0") && chdir(argv[1]) == 0);

	/* Names of the root that realpath() does not resolve, and links to the three stdio names. */
	struct stat root;
	CHECK(stat("/", &root) == 0);
	CHECK(opens("/dev/null"));
	const int dev = open("/dev", O_RDONLY);
	CHECK(dev >= 0 && guest_sys_own_fd(&gs, dev, &ret) == 0 && refused((uint64_t)dev, "fd/0") && refused((uint64_t)dev, "stdin") && refused((uint64_t)AT_FDCWD, "/dev/stdin/"));
	const char *const name[] = {"fd/0", "stdin", "stdout", "stderr"};
	for (int i = 0; i < 4; i++) {
		snprintf(path, sizeof path, "/.vol/%d/2/dev/%s", (int)root.st_dev, name[i]);
		CHECK(refused((uint64_t)AT_FDCWD, path));
		char ln[16], tgt[32];
		snprintf(ln, sizeof ln, "link%d", i);
		snprintf(tgt, sizeof tgt, "/dev/%s", name[i]);
		CHECK(symlink(tgt, ln) == 0 && refused((uint64_t)AT_FDCWD, ln));
	}

	if (access("/.resolve/1/dev/fd", F_OK) == 0) CHECK(refused((uint64_t)AT_FDCWD, "/.resolve/1/dev/fd/0")); /* it follows no link there */

	/* ".." after a link goes up from the link's target, not from its name. */
	CHECK(symlink("/usr/share", "share") == 0);
	CHECK(refused((uint64_t)AT_FDCWD, "share/../../dev/fd/0"));
	CHECK(opens("share/../bin/true"));

	/* A chain of links: seven are followed, nine are too many to follow. */
	CHECK(symlink("file", "c1") == 0 && symlink("/dev/stdin", "e1") == 0);
	for (int i = 2; i <= 9; i++) {
		char ln[8], tgt[8];
		snprintf(ln, sizeof ln, "c%d", i);
		snprintf(tgt, sizeof tgt, "c%d", i - 1);
		CHECK(symlink(tgt, ln) == 0);
		ln[0] = tgt[0] = 'e';
		CHECK(symlink(tgt, ln) == 0);
	}
	CHECK(opens("c7") && !opens("c9"));
	CHECK(refused((uint64_t)AT_FDCWD, "e3") && refused((uint64_t)AT_FDCWD, "e9"));

	/* 4 levels: F_GETPATH still names the directory, but directory plus path is past PATH_MAX. 7: it cannot. */
	for (int depth = 1; depth <= 7; depth++) {
		CHECK(mkdir(seg, 0700) == 0 || errno == EEXIST);
		CHECK(chdir(seg) == 0);
		if (depth != 4 && depth != 7) continue;
		int dir = open(".", O_RDONLY);
		CHECK(dir >= 0 && (fcntl(dir, F_GETPATH, path) == 0) == (depth == 4));
		CHECK(guest_sys_own_fd(&gs, dir, &ret) == 0);
		CHECK(refused((uint64_t)AT_FDCWD, up) && refused((uint64_t)dir, up));
		/* down one level first: the path's far end is past PATH_MAX although the cwd and the path are short of it */
		char down[1024];
		snprintf(down, sizeof down, "%s/%s", seg, up);
		CHECK(mkdir(seg, 0700) == 0 || errno == EEXIST);
		CHECK(refused((uint64_t)AT_FDCWD, down));
		CHECK(chdir("/") == 0);
		CHECK(refused((uint64_t)dir, up));
		CHECK(fchdir(dir) == 0);
		/* ordinary files there stay reachable */
		touch("f");
		snprintf(path, sizeof path, "%s/g", seg);
		touch(path);
		uint64_t r = 0;
		CHECK(opens("f") && opens(path));
		CHECK(guest_sys_openat(&gs, (uint64_t)dir, "f", O_RDONLY, 0, &r) == 0 && close((int)r) == 0);
	}

	/* A short path through two links into a tree deeper than PATH_MAX, from outside it. */
	CHECK(chdir(argv[1]) == 0 && symlink(seg4, "s1") == 0 && chdir("s1") == 0 && symlink(seg3, "s2") == 0);
	CHECK(chdir(argv[1]) == 0);
	snprintf(path, sizeof path, "s1/s2/%s", up);
	CHECK(refused((uint64_t)AT_FDCWD, path));
	touch("s1/s2/h");
	CHECK(opens("s1/s2/h"));
	/* directory of the link plus its target does not fit: the check cannot follow it, so it refuses */
	char far[1024] = "";
	for (int i = 0; i < 300; i++) strcat(far, "./");
	strcat(far, up);
	CHECK(chdir("s1") == 0 && symlink(far, "far") == 0 && chdir(argv[1]) == 0);
	snprintf(path, sizeof path, "%s/far", seg4); /* s1's own name */
	CHECK(refused((uint64_t)AT_FDCWD, path));

	const int top = open(".", O_RDONLY);
	CHECK(top >= 0 && guest_sys_own_fd(&gs, top, &ret) == 0 && refused((uint64_t)top, path));
	CHECK(mkdir("outer", 0700) == 0 && mkdir("outer/inner", 0700) == 0);
	touch("outer/inner/f");
	CHECK(chdir("outer/inner") == 0 && chmod("..", 0) == 0);
	CHECK(opens("f"));
	CHECK(chmod(argv[1], 0700) == 0 && chdir(argv[1]) == 0 && chmod("outer", 0700) == 0);
	CHECK(mkdir("gone", 0700) == 0 && chdir("gone") == 0 && rmdir("../gone") == 0);
	uint64_t none = 0;
	CHECK(guest_sys_open(&gs, "x", O_RDONLY, 0, &none) == ENOENT);
	CHECK(chdir(argv[1]) == 0);

	/* A dup of fd 0 stays read-only, a dup of fd 1 or 2 write-only; mask 0 (close and friends) reaches both. */
	uint64_t in, out, in2, in3, in4;
	CHECK(guest_sys_dup(&gs, 0, &in) == 0 && guest_sys_dup(&gs, 1, &out) == 0);
	CHECK(guest_sys_dup(&gs, in, &in2) == 0);
	int fd = -1;
	CHECK(guest_sys_fcntl_check(&gs, in, F_DUPFD, 100, "pc", 0, &fd, &in3) == 0);
	CHECK(guest_sys_dup2(&gs, in, 120, &in4) == 0);
	const uint64_t ins[] = {in, in2, in3, in4};
	for (int i = 0; i < 4; i++) {
		CHECK(guest_sys_host_fd(&gs, ins[i], 1) == (int)ins[i]);
		CHECK(guest_sys_host_fd(&gs, ins[i], 6) == -1);
		CHECK(guest_sys_host_fd(&gs, ins[i], 7) == (int)ins[i]);
		CHECK(guest_sys_host_fd(&gs, ins[i], 0) == (int)ins[i]);
	}
	CHECK(guest_sys_host_fd(&gs, out, 6) == (int)out && guest_sys_host_fd(&gs, out, 1) == -1);
	uint64_t err, plain;
	CHECK(guest_sys_dup(&gs, 2, &err) == 0 && guest_sys_host_fd(&gs, err, 6) == (int)err && guest_sys_host_fd(&gs, err, 1) == -1);
	CHECK(guest_sys_close(&gs, in) == 0 && guest_sys_host_fd(&gs, in, 7) == -1);
	CHECK(guest_sys_open(&gs, "file", O_RDWR, 0, &plain) == 0 && plain == in && guest_sys_host_fd(&gs, plain, 6) == (int)plain);
	CHECK(guest_sys_dup2(&gs, plain, in4, &in4) == 0 && guest_sys_host_fd(&gs, in4, 6) == (int)in4);
	/* each way of duplicating records which of 0, 1 and 2 it came from */
	for (int src = 0; src < 3; src++) {
		uint64_t d[4];
		CHECK(guest_sys_dup(&gs, (uint64_t)src, &d[0]) == 0 && guest_sys_dup2(&gs, (uint64_t)src, 130 + (uint64_t)src, &d[1]) == 0);
		CHECK(guest_sys_fcntl_check(&gs, (uint64_t)src, F_DUPFD, 140, "pc", 0, &fd, &d[2]) == 0);
		CHECK(guest_sys_fcntl_check(&gs, (uint64_t)src, F_DUPFD_CLOEXEC, 150, "pc", 0, &fd, &d[3]) == 0);
		CHECK(fcntl((int)d[2], F_GETFD) == 0 && fcntl((int)d[3], F_GETFD) == FD_CLOEXEC);
		for (int i = 0; i < 4; i++) {
			CHECK(guest_sys_host_fd(&gs, d[i], src ? 6 : 1) == (int)d[i]);
			CHECK(guest_sys_host_fd(&gs, d[i], src ? 1 : 6) == -1);
		}
	}
	return 0;
}
EOF

build_run() { # GUEST_SYS_C NAME; prints the exit status
	local bin="$OUT/$2" rc=0
	clang -arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -I"$MLDR" "$OUT/unit.c" "$1" "$OUT/gmem.o" -o "$bin" >&2 || fail "$2: build failed"
	rm -rf "$OUT/deep"
	mkdir "$OUT/deep"
	perl -e 'alarm 20; exec @ARGV' "$bin" "$OUT/deep" </dev/null >/dev/null 2>"$bin.err" || rc=$?
	echo "$rc"
}

clang -arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -fno-builtin -fno-stack-protector -ffreestanding \
	-I"$MLDR" -I"$REPO/src/startup/mldr" -c "$MLDR/gmem.c" -o "$OUT/gmem.o"
rc="$(build_run "$MLDR/guest_sys.c" unit)"
[ "$rc" = 0 ] || fail "unit rc=$rc: $(cat "$OUT/unit.err")"
echo "  ok: /dev/fd refused under other names and past PATH_MAX, ordinary files there open; a stdio dup keeps its direction"

mut() { # NAME OLD NEW [OLD NEW]...
	python3 -I - "$MLDR/guest_sys.c" "$OUT/$1.c" "${@:2}" <<'PY'
import pathlib, sys
src, dst, *pairs = sys.argv[1:]
s = pathlib.Path(src).read_text()
for old, new in zip(pairs[::2], pairs[1::2]):
    assert s.count(old) == 1, f"anchor matched {s.count(old)} times: {old!r}"
    s = s.replace(old, new, 1)
pathlib.Path(dst).write_text(s)
PY
	local rc
	rc="$(build_run "$OUT/$1.c" "$1")"
	{ [ "$rc" = 1 ] && grep -q '^check failed' "$OUT/$1.err"; } || fail "mutation $1 not caught (rc=$rc)"
	echo "  ok: mutation '$1' caught"
}

mut dirfd_not_compared 'if (path[0] != '\''/'\'' && fstatat(dirfd, ".", &st, 0) == 0 &&' 'if (path[0] != '\''/'\'' && fstatat(dirfd, ".", &st, 0) == 1 &&'
mut prefix_not_compared 'if (fstatat(dirfd, pre, &st, 0) == 0 &&' 'if (fstatat(dirfd, pre, &st, 0) == 1 &&'
mut link_not_followed 'if (l <= 0) return false;' 'if (l <= PATH_MAX) return false;'
mut long_target_fails_open '>= (int)sizeof tgt) return true;' '>= (int)sizeof tgt) return false;'
mut depth_limit_one 'if (depth >= 8 ||' 'if (depth >= 1 ||'
mut dup_direction_unchecked '!((stdio >> (gs->stdio_dup[fd] - 1)) & 1u)' '0'
mut direction_outlives_fd $'\tgs->stdio_dup[hfd] = 0;\n' '' $'\tgs->stdio_dup[fd] = 0;\n' ''
mut stderr_dup_as_stdin 'return (uint8_t)(fd + 1);' 'return (uint8_t)(fd == 2 ? 1 : fd + 1);'
mut inode_not_compared '&st, 0) == 0 && st.st_dev == devfd.st_dev && st.st_ino == devfd.st_ino) return true;
	for' '&st, 0) == 0 && st.st_dev == devfd.st_dev) return true;
	for' 'pre, &st, 0) == 0 && st.st_dev == devfd.st_dev && st.st_ino == devfd.st_ino)' 'pre, &st, 0) == 0 && st.st_dev == devfd.st_dev)'
mut link_read_from_cwd 'readlinkat(dirfd, pre,' 'readlinkat(AT_FDCWD, pre,'
mut link_followed_from_cwd 'guest_sys_opens_dev_fd(tgt, dirfd, depth + 1)' 'guest_sys_opens_dev_fd(tgt, AT_FDCWD, depth + 1)'
mut dup2_records_stdin 'gs->stdio_dup[to] = alias;' 'gs->stdio_dup[to] = alias ? 1 : 0;'
mut dupfd_records_stdin 'gs->stdio_dup[r] = alias;' 'gs->stdio_dup[r] = alias ? 1 : 0;'
mut dupfd_cloexec_no_direction 'gs->stdio_dup[r] = alias;' 'gs->stdio_dup[r] = cmd == F_DUPFD ? alias : 0;'
mut dupfd_cloexec_not_owned 'if (cmd == F_DUPFD || cmd == F_DUPFD_CLOEXEC) {' 'if (cmd == F_DUPFD) {'
echo "guest_sys_fd OK"
