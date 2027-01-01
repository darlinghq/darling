#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# guest_sys_mt_test under ThreadSanitizer on the host arch (arch -x86_64 /bin/bash guest_sys_mt.sh under Rosetta), and the hand
# mutations that take the fd lock away from one function: each must end in a ThreadSanitizer race report, exit 66. Then the
# hang rows, built without it, and the mutations they catch.
# Scratch dir under $TMPDIR, removed on exit. Env: MUT=0 skips the mutations.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MLDR="$HERE/../../../src/startup/mldr/macos"
. "$MLDR/host/host_arch.sh"
D="$(mktemp -d "${TMPDIR:-/tmp}/gsmt.XXXXXX")"
trap 'rm -rf "$D"' EXIT

HANG=("fifo close" "fifo dup2" "pty close" "pty dup2" "fifo stdin")
plain() { # GUEST_SYS_SRC OUT: the hang rows; ThreadSanitizer would report the read against the close
	clang -arch "$HOST_ARCH" -O2 -g -Wall -Wextra -Werror -I"$MLDR" -DGUEST_SYS_SRC="\"$1\"" -o "$2" "$HERE/guest_sys_mt_test.c" "$MLDR/winalloc.c"
}
build() { # GUEST_SYS_SRC OUT
	clang -arch "$HOST_ARCH" -O2 -g -fsanitize=thread -Wall -Wextra -Werror -I"$MLDR" -o "$2" "$HERE/guest_sys_mt_test.c" "$1" "$MLDR/winalloc.c"
}
run() { TSAN_OPTIONS=abort_on_error=0:exitcode=66:halt_on_error=1:io_sync=0:symbolize=0 "$@" < /dev/null > "$D/out" 2>&1; } # the dup storms copy fd 0
passes() { # BINARY [STORM]
	local rc=0
	run "$@" || rc=$?
	grep '^ok\|^FAIL' "$D/out" || true
	{ [ "$rc" = 0 ] && grep -q '^ok guest_sys_mt ' "$D/out"; } || { echo "FAIL: control ${2:-mix} (rc=$rc)"; head -20 "$D/out"; exit 1; }
}

build "$MLDR/guest_sys.c" "$D/t"
for s in "" dup2 close own_fd host_fd dup fcntl pipe shares_stdio; do passes "$D/t" $s; done
plain "$MLDR/guest_sys.c" "$D/h"
for c in "${HANG[@]}"; do passes "$D/h" hang $c; done
passes "$D/h" table
passes "$D/h" mmap
grep " against " "$D/out"
passes "$D/h" held
grep " against " "$D/out"
[ "${MUT:-1}" = 1 ] || exit 0

# name|function: every fd_lock and fd_unlock in it is removed, and the storm of that name must report the race
for m in "dup2|int guest_sys_dup2(" "close|int guest_sys_close(" "own_fd|int guest_sys_own_fd(" "host_fd|int guest_sys_host_fd(" \
	"dup|int guest_sys_dup(" "fcntl|int guest_sys_fcntl_check(" "pipe|int guest_sys_pipe(" "shares_stdio|bool guest_sys_shares_stdio("; do
	name="${m%%|*}"
	python3 -I - "$MLDR/guest_sys.c" "$D/m.c" "${m#*|}" <<'PY'
import sys
s = open(sys.argv[1]).read()
head = "\n" + sys.argv[3]
assert s.count(head) == 1, "function not unique: " + sys.argv[3]
i = s.index(head)
j = s.index("\n}\n", i)
body = s[i:j]
assert body.count("fd_lock();") and body.count("fd_unlock();"), "no lock to remove"
open(sys.argv[2], "w").write(s[:i] + body.replace("fd_lock();", "").replace("fd_unlock();", "") + s[j:])
PY
	build "$D/m.c" "$D/m" || { echo "FAIL: mutant '$name' does not compile"; exit 1; }
	for _ in 1 2 3 4 5; do
		rc=0; run "$D/m" "$name" || rc=$?
		{ [ "$rc" = 66 ] && grep -q 'WARNING: ThreadSanitizer: data race' "$D/out"; } || { echo "FAIL: mutant '$name' (rc=$rc)"; head -20 "$D/out"; exit 1; }
	done
	echo "  caught 5/5 (rc=66): $name"
done

# name|row|status|text|old|new: one edit of guest_sys.c each, for the hang, table and mmap rows
hang_mutant() {
	python3 -I - "$MLDR/guest_sys.c" "$D/m.c" "$5" "$6" <<'PY'
import sys
s = open(sys.argv[1]).read()
assert s.count(sys.argv[3]) == 1, "pattern not unique: " + sys.argv[3]
open(sys.argv[2], "w").write(s.replace(sys.argv[3], sys.argv[4]))
PY
	plain "$D/m.c" "$D/m" || { echo "FAIL: mutant '$1' does not compile"; exit 1; }
	for _ in 1 2 3 4 5; do
		rc=0; "$D/m" $2 < /dev/null > "$D/out" 2>&1 || rc=$?
		{ [ "$rc" = "$3" ] && grep -qF "FAIL: $4" "$D/out"; } || { echo "FAIL: mutant '$1' (rc=$rc)"; head -20 "$D/out"; exit 1; }
	done
	echo "  caught 5/5 (rc=$3): $1"
}
for k in fifo pty; do
	hang_mutant "close under the lock ($k)" "hang $k close" 3 "hang: a call that must not wait did" \
		$'\tfd_unlock();\n\tconst int r = close(fd) != 0 ? errno : 0;\n\tfd_lock();\n' $'\tconst int r = close(fd) != 0 ? errno : 0;\n'
	hang_mutant "dup2 under the lock ($k)" "hang $k dup2" 3 "hang: a call that must not wait did" \
		$'\t\tfd_unlock();\n\t\tif (dup2(copy < 0 ? fd : copy, (int)to) < 0) err = errno;\n\t\tif (copy >= 0) close(copy);\n\t\tfd_lock();\n' $'\t\tif (dup2(copy < 0 ? fd : copy, (int)to) < 0) err = errno;\n\t\tif (copy >= 0) close(copy);\n'
done
hang_mutant "dup2 does not wait for a number in use" "hang fifo close" 3 "hang: a call that must not wait did" $'\tfd_wait_free(to);\n' $'\t;\n'
hang_mutant "alias not listed in flight" "hang fifo stdin" 1 "an alias of stdio in flight" $'\t\tgs->stdio_dup[to] = was || alias;' $'\t\t(void)alias;'
hang_mutant "private copy never closed" "table" 1 "a private copy was left open" $'\t\tif (copy >= 0) close(copy);\n' ''
hang_mutant "no dup2 when no copy can be made" "table" 1 "dup2 with a full table" $'\t\tif (mark_from && g_fd_busy[from]) {' $'\t\tif (copy < 0) { fd_unlock(); return EMFILE; }\n\t\tif (mark_from && g_fd_busy[from]) {'
hang_mutant "mark kept after a failed dup2" "table" 3 "hang: a call that must not wait did" $'\t\tfd_done(to);\n' $'\t\tif (!err) fd_done(to);\n'
hang_mutant "source mark kept" "table" 3 "hang: a call that must not wait did" $'\t\tif (mark_from) fd_done(from);\n' ''
hang_mutant "source never marked" "table" 1 "the source of a dup2 with a full table is not marked" 'mark_from = copy < 0 && from >= 3;' 'mark_from = false;'
# name|row|function|status|text, and old|new pairs: one edit of that function of guest_sys.c. by_number takes the place of
# fd_hold and fd_release there: one look at the table, then the number unheld.
fn_mutant() {
	python3 -I - "$MLDR/guest_sys.c" "$D/m.c" "$3" "${@:6}" <<'PY'
import sys
s = open(sys.argv[1]).read()
assert s.count("\n" + sys.argv[3]) == 1, "function not unique: " + sys.argv[3]
i = s.index("\n" + sys.argv[3])
j = s.index("\n}\n", i)
body = s[i:j]
for old, new in zip(sys.argv[4::2], sys.argv[5::2]):
    assert body.count(old) >= 1, "pattern not found: " + old
    body = body.replace(old, new)
peek = """
static int by_number(const struct guest_sys *gs, uint64_t fd, bool *alias)
{
	fd_lock();
	const int r = host_fd(gs, fd, 0);
	if (r >= 0) *alias = shares_stdio(gs, fd);
	fd_unlock();
	return r;
}
"""
out = s[:i] + body + s[j:]
k = out.index("static int own_fd(")
out = out[:k] + peek + out[k:]
for f in ("static int fd_hold(", "static void fd_release(", "static int by_number("):
    out = out.replace(f, "__attribute__((unused)) " + f)
open(sys.argv[2], "w").write(out)
PY
	plain "$D/m.c" "$D/m" || { echo "FAIL: mutant '$1' does not compile"; exit 1; }
	for _ in 1 2 3 4 5; do
		rc=0; "$D/m" $2 < /dev/null > "$D/out" 2>&1 || rc=$?
		{ [ "$rc" = "$4" ] && grep -qF "FAIL: $5" "$D/out"; } || { echo "FAIL: mutant '$1' (rc=$rc)"; head -20 "$D/out"; exit 1; }
	done
	echo "  caught 5/5 (rc=$4): $1 $(grep -c ' against ' "$D/out" | sed 's/.*/;/') $(grep ' against ' "$D/out" | tail -1)"
}
MMAP="int guest_sys_mmap("
fn_mutant "mmap by number" mmap "$MMAP" 1 "the stdin file was mapped shared" 'fd_hold(' 'by_number(' '	fd_release(hfd);' ''
fn_mutant "mmap keeps its mark" mmap "$MMAP" 1 "an mmap left a descriptor or a mark behind" '	fd_release(hfd);' ''
for c in "ftruncate|int guest_sys_ftruncate(" "futimes|int guest_sys_futimes(" "fionbio|int guest_sys_fionbio(" \
	"getdirentries|ssize_t guest_sys_getdirentries("; do
	fn_mutant "${c%%|*} by number" held "${c#*|}" 1 "${c%%|*} reached the stdin file" 'fd_hold(' 'by_number(' '	fd_release(fd);' ''
	fn_mutant "${c%%|*} keeps its mark" held "${c#*|}" 1 "a held call left its mark" '	fd_release(fd);' ''
done
fn_mutant "a second holder does not wait" held "static int fd_hold(" 1 "a second holder did not wait" '	fd_wait_free(fd);' ''
OPENAT="int guest_sys_openat("
fn_mutant "openat from the number" held "$OPENAT" 1 "openat reached the stdin file" '		dirfd = copy;' ''
fn_mutant "openat keeps its copy" held "$OPENAT" 1 "openat left a descriptor or a mark behind" 'if (copy >= 0) close(copy); /* of the directory */' ''
hang_mutant "copy on the lowest number" "held" 1 "openat did not get the lowest free number" \
	'for (int n = r.rlim_cur < (rlim_t)table ? (int)r.rlim_cur - 1 : table - 1; copy < 0 && n >= 3 && errno != EBADF; n--) copy = fcntl(fd, F_DUPFD_CLOEXEC, n);' \
	'copy = fcntl(fd, F_DUPFD_CLOEXEC, 3);'
fn_mutant "a holder looks up before it waits" held "static int fd_hold(" 1 "a holder that waited out a close used the number" \
	$'\tfd_wait_free(fd);\n\tconst int r = host_fd(gs, fd, 0);\n' $'\tconst int r = host_fd(gs, fd, 0);\n\tfd_wait_free(fd);\n'
hang_mutant "one waiter woken, not all" "held" 1 "a waiter slept through the release of its number" \
	'pthread_cond_broadcast(&g_fd_free)' 'pthread_cond_signal(&g_fd_free)'
fn_mutant "FIOCLEX checks and calls in two holds" held "int guest_sys_fioclex(" 1 "a FIOCLEX changed a descriptor of the host" \
	$'host_fd(gs, (uint32_t)fd_arg, ioctl_stdio(cmd));\n' $'host_fd(gs, (uint32_t)fd_arg, ioctl_stdio(cmd));\n\tfd_unlock();\n\tfd_lock();\n'
fn_mutant "getdirentries drops the position" held "ssize_t guest_sys_getdirentries(" 1 "a held call failed" 'if (n >= 0) *pos = base;' '(void)pos;'
echo "guest_sys_mt: ok ($HOST_ARCH)"
