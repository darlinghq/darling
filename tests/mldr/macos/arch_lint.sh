#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# ARCH_LINT: rejects new arm64-host idioms in the macOS port outside the seam headers (src/startup/mldr/macos/host/).
# Usage: arch_lint.sh [--update | --accept | --self-test]   (env ARCH_LINT_ROOT and ARCH_LINT_BASELINE override the tree and the baseline)
# A hit is "file<TAB>normalised line"; hits already in arch_lint.baseline pass, anything else fails. The baseline may only shrink:
# fix a hit by taking its value from a host/ha_*.h seam (or host_arch.sh in scripts), then run --update, which keeps only the
# entries that still hit (it can never add one). --accept is the deliberate, reviewed way to add: it prints every entry it adds.
# A guest build line (-arch arm64, -target arm64*) may carry "arch-lint: guest" in a comment; the marker on any other line fails.
# A line whose only hit is a 16 KiB-looking constant that is not a size (a protocol tag) may carry "arch-lint: not-page"; it fails
# on a line with size or page words, so put the reason on the line above, not after the marker.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="${ARCH_LINT_ROOT:-$(cd "$HERE/../../.." && pwd)}"
BASE="${ARCH_LINT_BASELINE:-$HERE/arch_lint.baseline}"
export LC_ALL=C

# Scope is the macOS port by default, so a new lane or engine directory is covered without an edit here: every directory named
# macos under src/startup/mldr, every directory under src/desktop-integration except the Linux desktop integration, and the tests.
LINUX_DESKTOP=darling-desktop
scope() {
	local d
	echo tests/mldr/macos
	(cd "$ROOT" && find src/startup/mldr -type d -name macos -prune 2> /dev/null) || true
	for d in "$ROOT"/src/desktop-integration/*/; do [ -d "$d" ] || continue; d="${d%/}"; d="${d##*/}"
		[ "$d" = "$LINUX_DESKTOP" ] || echo "src/desktop-integration/$d"; done
}
SCOPE=($(scope | sort -u))
# Paths that are seams or guest facts (plan section 10 tag N: arm64 guest code that assumes guest == host), excluded by rule, not baseline.
EXCLUDE='^(src/startup/mldr/macos/(host|libsystem|libcxx|libcxxabi|libdispatch)/|src/startup/mldr/macos/(sys|sys_arm64)\.h$|src/startup/mldr/macos/dyld-port/(rt|shim|shim-sdk|patches)/|tests/mldr/macos/arch_lint\.)'
# Idioms (plan section 10), matched case-insensitively. Integer suffixes (UL, u, ull) and spaced shifts are covered for the 16 KiB page.
W='[^0-9A-Za-z_]'
IDIOMS="tpidrro_el0|cntvct_el0|cntfrq_el0|svc[[:space:]]+#?(0x80|128)($W|\$)|dc[[:space:]]+cvau|ic[[:space:]]+ivau|__darwin_arm_|hw\.optional\.arm"
IDIOMS+="|uname[[:space:]]+-[mp]|hw\.machine|platform\.machine\(|(^|[^-])-arch[[:space:]=]+[\"']?(arm64|aarch64)|[\"']-arch[\"'][[:space:]]*,[[:space:]]*[\"'](arm64|aarch64)|-{1,2}target[= ]+(arm64|aarch64)"
IDIOMS+="|(arm64|aarch64)-apple|CMAKE_OSX_ARCHITECTURES[^#]*arm64|/opt/homebrew|__aarch64__|__arm64__|__arm64e__|__ARM_ARCH|TARGET_CPU_ARM64"
IDIOMS+="|MAP_JIT|pthread_jit_write_protect_np|sys_icache_invalidate|ARM_THREAD_STATE64|(^|$W)__pc($W|\$)"
IDIOMS+="|arch[[:space:]]+-(arm64|aarch64)|ARCHS[[:space:]]*[:+?]?=[[:space:]]*[\"']?(arm64|aarch64)|__x\\[|(^|$W)__lr($W|\$)|(^|$W)16[[:space:]]*\\*[[:space:]]*1024([[:space:]]*[^*[:space:]0-9A-Za-z_]|[[:space:]]*\$)"
# soft patterns are skipped on echo and printf lines (message text). An assigned arm64 counts anywhere else; a quoted "arm64" is a
# guest arch name (a table row, a --arch value) unless the same line queries the host arch
SOFT="=[[:space:]]*b?[\"']?(arm64|aarch64)($W|\$)"
QUOTED="b?[\"'](arm64|aarch64)[\"']"
HOSTQ="uname|machine|sysctl|host_arch|NXGetLocalArchInfo|hw\\.|\\\$\\(arch\\)"
# a line whose only hit is a 16 KiB-looking constant may say "arch-lint: not-page" (a protocol tag, not a page size)
NONPAGE="$IDIOMS"
IDIOMS+="|(^|$W)(16384|16383|0x4000|0x3fff)[uUlL]*($W|\$)|(^|$W)1[uUlL]*[[:space:]]*<<[[:space:]]*14($W|\$)"
ECHOLINE='^[[:space:]]*(echo|printf)[[:space:]]'
SIZECTX='mmap|mprotect|munmap|madvise|vm_|page|align|size|len|round|trunc|%|&[[:space:]]*~'
GUEST_BUILD='(-arch[[:space:]=]+|-{1,2}target[= ]+)(arm64|aarch64)'

# files(): what is scanned: known source extensions, plus .inc, plus extensionless text files (grep -I below skips binaries)
SCANNED='\.(c|h|cpp|hpp|cc|cxx|hh|inc|m|mm|s|S|sh|py|cmake|patch|pl)$|(^|/)(CMakeLists\.txt|Makefile)$|(^|/)[^./]+$'
files() {
	local d
	# tracked and untracked-not-ignored files only, so build output inside the scope is never scanned; find outside a git tree
	if git -C "$ROOT" rev-parse --is-inside-work-tree > /dev/null 2>&1; then
		git -C "$ROOT" ls-files -co --exclude-standard -- "${SCOPE[@]}" | { grep -E "$SCANNED" || true; }
	else
		for d in "${SCOPE[@]}"; do [ -d "$ROOT/$d" ] && (cd "$ROOT" && find "$d" -type f) || true; done | { grep -E "$SCANNED" || true; }
	fi | { grep -Ev "$EXCLUDE" || true; } | sort -u
}
norm() { sed -e 's/[[:space:]]\{1,\}/ /g' -e 's/^ //' -e 's/ $//'; }

notpage() { # drop a marked line only when nothing but the page constant matched
	local l
	while IFS= read -r l; do
		case "$l" in
		*"arch-lint: not-page"*) printf '%s\n' "$l" | grep -q -i -E -- "$NONPAGE|$SOFT" && printf '%s\n' "$l" ;;
		*) printf '%s\n' "$l" ;;
		esac
	done
}
hits() { # prints sorted "file<TAB>normalised line"
	local f
	files | while IFS= read -r f; do
		{ grep -I -i -E -- "$IDIOMS|$SOFT" "$ROOT/$f" 2> /dev/null | { grep -v -E -- "$ECHOLINE" || true; }
			grep -I -i -E -- "$IDIOMS" "$ROOT/$f" 2> /dev/null | { grep -E -- "$ECHOLINE" || true; }
			grep -I -i -E -- "$QUOTED" "$ROOT/$f" 2> /dev/null | { grep -i -E -- "$HOSTQ" || true; } | { grep -v -E -- "$ECHOLINE" || true; } |
				{ grep -v -i -E -- "$IDIOMS|$SOFT" || true; }; } | { grep -v 'arch-lint: guest' || true; } | notpage | norm | sed "s|^|$f	|" || true
	done | sort
}
misuse() { # a marker where it does not belong: guest on a non-build line, not-page in a size or page context
	local f
	files | while IFS= read -r f; do
		grep -I -F 'arch-lint: guest' "$ROOT/$f" 2> /dev/null | { grep -v -E -- "$GUEST_BUILD" || true; } | norm | sed "s|^|$f	|" || true
		grep -I -F 'arch-lint: not-page' "$ROOT/$f" 2> /dev/null | { sed 's/arch-lint: not-page//' | grep -i -E -- "$SIZECTX" || true; } | norm | sed "s|^|$f	|" || true
	done | sort
}

case "${1:-}" in
--update) # shrink only: write base AND current hits
	[ -f "$BASE" ] || { echo "arch_lint: baseline $BASE missing (--accept creates it)" >&2; exit 2; }
	CUR="$(mktemp)"; trap 'rm -f "$CUR"' EXIT
	hits > "$CUR"
	OLD="$(wc -l < "$BASE" | tr -d ' ')"
	NEWN="$(comm -13 "$BASE" "$CUR" | wc -l | tr -d ' ')"
	comm -12 "$BASE" "$CUR" > "$BASE.tmp" && mv "$BASE.tmp" "$BASE"
	echo "arch_lint: baseline $(basename "$BASE") $OLD -> $(wc -l < "$BASE" | tr -d ' ') entries"
	if [ "$NEWN" -gt 0 ]; then echo "arch_lint: $NEWN new hit(s) NOT added (--update only shrinks); fix them or review and use --accept" >&2; exit 1; fi
	exit 0 ;;
--accept) # deliberate growth, for review: the baseline becomes the current hits; every added entry is printed
	CUR="$(mktemp)"; trap 'rm -f "$CUR"' EXIT
	hits > "$CUR"
	[ -f "$BASE" ] || : > "$BASE"
	comm -13 "$BASE" "$CUR" | sed 's/\t/: /; s/^/arch_lint: accepted: /'
	N="$(comm -13 "$BASE" "$CUR" | wc -l | tr -d ' ')"
	cp "$CUR" "$BASE"
	echo "arch_lint: baseline $(basename "$BASE") has $(wc -l < "$BASE" | tr -d ' ') entries ($N added)"; exit 0 ;;
--self-test)
	T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
	M="$T/src/startup/mldr/macos"; mkdir -p "$M/host" "$M/libsystem" "$M/tools" "$T/tests/mldr/macos"
	printf 'int ok;\n' > "$M/a.c"
	: > "$T/base"
	run() { ARCH_LINT_ROOT="$T" ARCH_LINT_BASELINE="$T/base" "$HERE/arch_lint.sh" "$@" > "$T/out" 2>&1; }
	die() { echo "FAIL self-test: $1"; [ ! -f "$T/out" ] || cat "$T/out"; exit 1; }
	run || die "a clean tree failed"
	# plant FILE-RELATIVE-TO-M CONTENT: on an empty baseline the lint must fail and name the planted line
	plant() {
		mkdir -p "$(dirname "$M/$1")"; printf '%s\n' "$2" > "$M/$1"
		if run; then die "a planted idiom passed on an empty baseline: $2"; fi
		grep -qF -- "$(printf '%s' "$2" | norm)" "$T/out" || die "the failure does not name the planted line: $2"
		rm -f "$M/$1"
	}
	plant p.c '__asm__("mrs %0, tpidrro_el0");'
	plant p.c '__asm__("mrs %0, CNTVCT_EL0");'
	plant p.c '__asm__("mrs %0, Cntfrq_El0");'
	plant p.c '#define A 16384UL'
	plant p.c '#define B 0x4000u'
	plant p.c '#define C 0x4000ull'
	plant p.c '#define D (1UL << 14)'
	plant p.c 'void *m = mmap(0, 1, 7, MAP_JIT, -1, 0);'
	plant p.c 'pthread_jit_write_protect_np(0);'
	plant p.c 'sys_icache_invalidate(p, n);'
	plant p.c 'ctx->__ss.__pc = 1;'
	plant p.c 'x = ARM_THREAD_STATE64;'
	plant p.c 'if (strcmp(machine, "arm64") == 0) {}'
	plant p.py 'if subprocess.check_output(["arch"]).strip() == b"arm64": pass'
	plant p.c '__asm__("svc #0x80"); int t = 0x4000; // arch-lint: not-page'
	plant p.c 'if (!strcmp(sysctl_str("hw.machine"), "arm64")) host_is_arm = 1;'
	plant p.py 'subprocess.run(["clang", "-arch", "arm64", "host.c"])'
	plant p.c '#ifdef __ARM_ARCH'
	plant p.c '#if defined(__arm64e__)'
	plant p.c '#if TARGET_CPU_ARM64'
	plant p.c '__asm__("mov x16, %0; svc 0x80");'
	plant p.c '__asm__("svc #128");'
	plant p.c '__asm__("svc #0x80");'
	plant p.c '#ifdef __aarch64__'
	plant p.c 'asm("dc cvau, x0"); asm("ic ivau, x0");'
	plant p.c 'x = __darwin_arm_thread_state64_get_pc(s);'
	plant x.inc 'cntvct_el0'
	plant tools/helper 'cntvct_el0'
	plant p.sh 'clang -arch=arm64 x.c'
	plant p.sh 'clang -arch	arm64 x.c'
	plant p.sh 'clang -arch arm64 y.c'
	plant p.sh 'clang --target=arm64-apple-macos11 x.c'
	plant p.sh 'clang -target aarch64-apple-darwin x.c'
	plant p.sh 'clang -target arm64 x.c'
	plant p.sh 'A=arm64; clang -arch $A x.c'
	plant p.sh 'm=$(arch); [ "$(sysctl -n hw.machine)" = arm64 ]'
	plant p.sh 'x=$(uname -p)'
	plant p.sh 'x=$(uname -m)'
	plant p.sh 'cmake -DCMAKE_OSX_ARCHITECTURES=arm64 .'
	plant p.sh 'export PATH=/opt/homebrew/bin:$PATH'
	plant p.sh 'ARCHS=arm64 make'
	plant p.sh 'arch -arm64 ./run'
	plant p.sh 'clang -arch "arm64" x.c'
	plant p.sh "clang -arch 'arm64' x.c"
	plant p.sh 'echo x; clang -arch arm64 x.c'
	plant p.c 'ctx->__ss.__x[3] = 0;'
	plant p.c 'v = ctx->__ss.__lr;'
	plant p.c '#define PG (16 * 1024)'
	plant p.c '#define E 0x4000ULL'
	plant p.c '#define F (1ULL << 14)'
	plant fix.patch '+#define PG 16384'
	plant fix.pl 'my $m = `uname -m`;'
	plant p.py 'import platform; assert platform.machine() == "arm64"'
	plant p.py "assert os.uname().machine == 'arm64'"
	plant p.py 'sysctl = "hw.optional.arm.FEAT_LSE"'
	# controls: seams, guest paths and a marked guest build line pass; HOST_ARCH users pass
	printf 'cntvct_el0 16384 svc #0x80\n' > "$M/libsystem/g.s"; printf 'cntvct_el0 MAP_JIT 0x4000UL\n' > "$M/host/h.h"
	printf 'clang -arch arm64 g.c # arch-lint: guest\nclang -target arm64-apple-macos g.c # arch-lint: guest\n' > "$M/b.sh"
	printf 'require_host_arch arm64 "FEX is arm64-host only"\nclang -arch "$HOST_ARCH" h.c\n' > "$M/c.sh"
	printf 'echo "== arm64 guest is raw syscalls only"\nprintf "arm64 = %%s\\n" x\nsysctlbyname("sysctl.proc_translated", 0, 0, 0, 0);\n' > "$M/d.sh"
	run || die "echo/printf messages naming arm64, or a proc_translated check, failed"
	printf '{ DMAC_ARM64, "arm64", 0x0100000cu, 14, 0, 1 },\nneg "x" 67 "y" --arch arm64 "$G/fat"\nusage: dmac run [--arch arm64|x86_64|i386|ppc] PROG\n' > "$M/e.c"
	run || die "guest arch names (a table row, a --arch value, usage text) failed"
	printf 'enum { T_U64 = 0x4000 }; // arch-lint: not-page\n' > "$M/f.c"
	run || die "a not-page marker on a protocol constant failed"
	printf 'void *m = mmap(0, 0x4000 /* arch-lint: not-page */, 3, 0x1002, -1, 0);\n' > "$M/g.c"
	if run; then die "a not-page marker in a size context passed"; fi
	rm -f "$M/g.c"
	mkdir -p "$T/src/startup/mldr/emu/newengine/macos" "$T/src/desktop-integration/newlane" "$T/src/desktop-integration/darling-desktop"
	printf 'int x = 16384;\n' > "$T/src/desktop-integration/darling-desktop/linux.c"
	run || die "the Linux desktop integration was scanned"
	rm -rf "$T/src/desktop-integration/darling-desktop"
	for d in src/startup/mldr/emu/newengine/macos src/desktop-integration/newlane; do
		printf 'int x = 16384;\n' > "$T/$d/n.c"
		if run; then die "a new directory $d was not scanned"; fi
		rm -f "$T/$d/n.c"
	done
	run || die "guest paths, seam files, a marked guest build or a HOST_ARCH user failed"
	# in a git tree, ignored files (build output) are not scanned, and new files that are not added yet are
	git -C "$T" init -q
	printf '/src/startup/mldr/macos/out/\n' > "$T/.gitignore"
	mkdir -p "$M/out"; printf 'int x = 16384;\n' > "$M/out/n.c"
	run || die "a git-ignored file was scanned"
	plant n.c 'int x = 16384;'
	printf 'int x = 16384;\n' > "$M/t.c"; git -C "$T" add src/startup/mldr/macos/t.c
	if run; then die "a tracked file was not scanned"; fi
	rm -f "$M/t.c"
	rm -rf "$M/out" "$T/.git" "$T/.gitignore"
	# the guest marker is only for guest build lines
	printf '__asm__("svc #0x80"); // arch-lint: guest\n' > "$M/host_code.c"
	if run; then die "the guest marker on a non-build line passed"; fi
	grep -q 'marker where it does not belong' "$T/out" || die "the failure does not explain the marker misuse"
	printf 'int x = 16384; // arch-lint: guest\n' > "$M/host_code.c"
	if run; then die "the guest marker hid a page constant on a non-build line"; fi
	rm -f "$M/host_code.c"
	run || die "the clean tree after the plants failed"
	# baseline mechanics: occurrences are counted, removed hits go stale, --update only shrinks, --accept adds and says so
	printf 'long t(void){ long v; __asm__("mrs %%0, tpidrro_el0" : "=r"(v)); return v; }\n' >> "$M/a.c"
	if run; then die "a planted new hit passed"; fi
	run --update && die "--update succeeded with a new hit"
	[ ! -s "$T/base" ] || die "--update added an entry to the baseline"
	run --accept || die "--accept failed"
	grep -q 'accepted: .*tpidrro_el0' "$T/out" || die "--accept did not print the added entry"
	[ "$(wc -l < "$T/base" | tr -d ' ')" = 1 ] || die "--accept did not write the entry"
	run || die "an accepted hit failed"
	printf '\n\n  \tlong t(void){ long v; __asm__("mrs %%0, tpidrro_el0" : "=r"(v)); return v; }\n' >> "$M/a.c"
	if run; then die "a second identical hit passed (baseline counts occurrences)"; fi
	run --update && die "--update accepted a second identical hit"
	[ "$(wc -l < "$T/base" | tr -d ' ')" = 1 ] || die "--update changed the baseline count upward"
	printf 'int ok;\n' > "$M/a.c"
	run || die "a removed hit with a stale baseline entry failed"
	run --update || die "--update failed on a shrinking baseline"
	[ ! -s "$T/base" ] || die "--update did not drop the stale entry"
	echo "arch_lint self-test OK"; exit 0 ;;
"") ;;
*) echo "usage: arch_lint.sh [--update | --accept | --self-test]" >&2; exit 2 ;;
esac

[ -f "$BASE" ] || { echo "FAIL: baseline $BASE missing (arch_lint.sh --accept creates it)"; exit 2; }
NEW="$(mktemp)"; MIS="$(mktemp)"; trap 'rm -f "$NEW" "$MIS"' EXIT
hits | comm -13 "$BASE" - > "$NEW"
misuse > "$MIS"
STALE="$(hits | comm -23 "$BASE" - | wc -l | tr -d ' ')"
RC=0
if [ -s "$MIS" ]; then
	echo "FAIL arch_lint: a marker where it does not belong ('arch-lint: guest' only on -arch arm64 / -target arm64* guest build lines; 'arch-lint: not-page' never in a size or page context):"
	sed 's/\t/: /' "$MIS"
	RC=1
fi
if [ -s "$NEW" ]; then
	echo "FAIL arch_lint: $(wc -l < "$NEW" | tr -d ' ') arm64-host idiom(s) outside the seams and the baseline:"
	sed 's/\t/: /' "$NEW"
	echo "Take the value from src/startup/mldr/macos/host/ha_*.h (or host_arch.sh in scripts); mark a real guest build line with 'arch-lint: guest'."
	RC=1
fi
[ "$RC" = 0 ] || exit 1
echo "arch_lint OK ($(wc -l < "$BASE" | tr -d ' ') baselined, $STALE stale; shrink with --update)"
