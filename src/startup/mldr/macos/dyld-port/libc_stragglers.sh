#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Host-differential, bidirectional export-gate, and mutation suite for the 20 B4 libc stragglers.
# Needs run.sh's $OUT/test/{launch,dyld}; env OUT, MUSL.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/dyld/out}"
T="$OUT/test"
D="$OUT/stragglers"
LS="$REPO/src/startup/mldr/macos/libsystem"
export MUSL="${MUSL:-$REPO/build-macos/musl}"
[ -x "$T/launch" ] && [ -x "$T/dyld" ] || { echo "FAIL: $T/launch and $T/dyld are missing; run run.sh"; exit 2; }
mkdir -p "$D/ls" "$D/root/usr/lib" "$D/root/app" "$D/ref" "$D/work"
R="$(cd "$D/root" && pwd -P)"
W="$(cd "$D/work" && pwd -P)"
. "$HERE/lib_d0.sh"

"$LS/build.sh" "$LS" "$D/ls"
dyld_info -fixups "$D/ls/libSystem.B.dylib" | sed -n '/segment/,$p' | tail -n +2 | grep -q . && die "libSystem.B.dylib carries rebase/bind fixups"
cp "$D/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib"
guest "$R/app/stragglers_probe" "$HERE/libc/stragglers_probe.c"
clang -arch arm64 -O2 -Wall -Wno-unused-value "$HERE/libc/stragglers_probe.c" -o "$D/ref/stragglers_probe"
sign "$D/ref/stragglers_probe"
[ "$(otool -L "$R/app/stragglers_probe" | tail -n +2 | wc -l | tr -d ' ')" = 1 ] && otool -L "$R/app/stragglers_probe" | grep -q '^	/usr/lib/libSystem.B.dylib ' || die "stragglers_probe has extra dependencies"
[ "$(nm -gU "$D/ls/libSystem.B.dylib" | awk '{print $3}' | LC_ALL=C sort | tr '\n' ' ')" = "$(python3 -I "$LS/tbd_symbols.py" "$LS/libSystem.tbd" | LC_ALL=C sort | tr '\n' ' ')" ] || die "dylib exports differ from libSystem.tbd"
echo "ok: built stragglers_probe (single dependency) and host reference; zero fixups; exact tbd parity"

printf '42 0x1a word\n17\n' > "$W/stdin.txt"

NEED="_scanf _fscanf _vscanf _vfscanf _vsscanf _fgetpos _fsetpos _tmpfile _putenv _posix_memalign _mkdir _rmdir _opendir _readdir _closedir _rewinddir _dirfd _popen _pclose _system"
exp="$(python3 -I "$LS/tbd_symbols.py" "$LS/libSystem.tbd" | LC_ALL=C sort)"
imp="$(nm -u "$R/app/stragglers_probe" | awk '{print $NF}' | LC_ALL=C sort -u)"
need="$(echo "$NEED" | tr ' ' '\n' | LC_ALL=C sort)"
bad="$(LC_ALL=C comm -23 <(echo "$imp") <(echo "$exp") | tr '\n' ' ')"; [ -z "$bad" ] || die "imported but not exported: $bad"
bad="$(LC_ALL=C comm -23 <(echo "$need") <(echo "$exp") | tr '\n' ' ')"; [ -z "$bad" ] || die "missing from tbd: $bad"
bad="$(LC_ALL=C comm -23 <(echo "$need") <(echo "$imp") | tr '\n' ' ')"; [ -z "$bad" ] || die "not imported by stragglers_probe: $bad"
echo "ok: bidirectional gate passed for all 20 B4 straggler exports"

strag_check() {
	local root="$1" sub="$W/run_$(date +%s)_$$_$RANDOM" rc1=0 rc2=0
	mkdir -p "$sub/ours" "$sub/ref"
	(cd "$sub/ours" && limit env -i PATH=/usr/bin:/bin "$T/launch" --root "$root" "$T/dyld" "$root/app/stragglers_probe" "$sub/ours" < "$W/stdin.txt" > "$D/ours.out" 2> "$D/ours.err") || rc1=$?
	echo "$rc1" > "$D/ours.rc"
	(cd "$sub/ref" && limit env -i PATH=/usr/bin:/bin "$D/ref/stragglers_probe" "$sub/ref" < "$W/stdin.txt" > "$D/ref.out" 2> "$D/ref.err") || rc2=$?
	echo "$rc2" > "$D/ref.rc"
	for k in out err rc; do
		cmp -s "$D/ours.$k" "$D/ref.$k" || { echo "FAIL: stragglers_probe differs on $k"; diff "$D/ref.$k" "$D/ours.$k" | head -10; return 1; }
	done
	[ -s "$D/ours.out" ] || { echo "FAIL: empty output"; return 1; }
}

strag_check "$R" || die "host differential failed"
echo "ok: stragglers_probe stdout, stderr, and exit status match host macOS identically"

RUN="$(date +%Y%m%d-%H%M%S)-$$"
mkdir -p "$D/mut/$RUN"
MUT_CHECK=strag_check
mutate putenv_noeq_ok ours libc/patches/0004-env-one-rm-add.patch 's/^+\t\treturn -1;/+\t\treturn 0;/'
mutate fsetpos_noop musl src/stdio/fsetpos.c 's/__fseeko(f, \*(const long long \*)pos, SEEK_SET)/0/'
mutate memalign_bad_align_ok ours libsystem_malloc.c 's/(alignment & (alignment - 1)) != 0/0/'
mutate memalign_unaligned ours libsystem_malloc.c 's/unsigned long aligned = .*/unsigned long aligned = base;/'
mutate readdir_skips_dirs ours libc/glue/dirent.c 's/if (d->cur.d_ino == 0) continue;/if (d->cur.d_ino == 0 || d->cur.d_type == 4) continue;/'
mutate system_wrong_status ours libc/glue/proc.c 's/if (wait_child((pid_t)pid, &st) < 0) return -1;/if (wait_child((pid_t)pid, \&st) < 0) return -1; st = 0;/'
echo "libc_stragglers PASS"
