#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# guest_sys.c fd policy: the direction of a dup of a stdio fd. Env: OUT.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
MLDR="$REPO/src/startup/mldr/macos"
OUT="${OUT:-$REPO/build-macos/tests/guest_sys_fd}"
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
fail() { echo "FAIL: $*"; exit 4; }
. "$MLDR/host/host_arch.sh"
trap 'rm -rf "$OUT/deep"' EXIT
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

static void touch(const char *name)
{
	const int fd = open(name, O_CREAT | O_WRONLY, 0600);
	CHECK(fd >= 0 && close(fd) == 0);
}

int main(int argc, char **argv)
{
	CHECK(argc == 2 && chdir(argv[1]) == 0);
	touch("file");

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
echo "  ok: a stdio dup keeps its direction"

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

mut dup_direction_unchecked '!((stdio >> (gs->stdio_dup[fd] - 1)) & 1u)' '0'
mut direction_outlives_fd $'\tgs->stdio_dup[hfd] = 0;\n' '' $'\tgs->stdio_dup[fd] = 0;\n' ''
mut stderr_dup_as_stdin 'return (uint8_t)(fd + 1);' 'return (uint8_t)(fd == 2 ? 1 : fd + 1);'
echo "guest_sys_fd OK"
