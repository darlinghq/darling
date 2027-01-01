#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds what the dmac tests read (engines, private libSystems, guests, host reference builds) by running the harness
# script of each part, one at a time, each into its default place under build-macos/ of this checkout. Every harness
# also runs its own checks, so a step fails when they do; steps that need a failed one are named and not run. Outputs of
# an earlier run stay in place after a failure, so run ci.sh only once this exits 0. Needs an arm64 host, as the
# harnesses do. Usage: inputs.sh [arm64|x86_64|i386|ppc]... (default: all four); re-runs are incremental where the
# harness is.
# Env: JOBS (default 4), MUSL (default build-macos/musl, which is fetched if absent), LD64 (i386) and PPC_PREFIX (ppc):
# the toolchain of BUILD_GCC=1 tests/mldr/macos/probes/toolchain/run.sh, default build-macos/toolchain/prefix,
# DOLPHIN_PPC_SRC (a local clone, see emu/ppc/macos), MIN_FREE_GIB (default 10; no step starts below it).
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
. "$HERE/engine_check.sh" # record_engines: which commit each engine was built from, for ci.sh
. "$REPO/src/startup/mldr/macos/host/host_arch.sh"
B="$REPO/build-macos"; T="$REPO/tests/mldr/macos"; S="$REPO/src/startup/mldr"; L="$B/inputs-logs"
MIN="${MIN_FREE_GIB:-10}"; case "$MIN" in ''|*[!0-9]*) echo "inputs: MIN_FREE_GIB must be a number of GiB"; exit 64 ;; esac
[ $# != 0 ] || set -- arm64 x86_64 i386 ppc
WANT=" $* "; ok=0; bad=0; skipped=0
for a in "$@"; do
	case "$a" in arm64|x86_64|i386|ppc) ;; *) echo "usage: inputs.sh [arm64|x86_64|i386|ppc]..."; exit 64 ;; esac
done
wants() { case "$WANT" in *" $1 "*) return 0 ;; *) return 1 ;; esac; }
require_host_arch arm64 "the harnesses inputs.sh runs need one"
LD=bin/powerpc-apple-darwin8-ld; PPC_PREFIX="${PPC_PREFIX:-$B/toolchain/prefix}"; LD64="${LD64:-$B/toolchain/prefix/$LD}"
if wants i386 && [ ! -x "$LD64" ]; then echo "inputs: no i386 linker at LD64=$LD64 (tests/mldr/macos/probes/toolchain/run.sh builds it)"; exit 2; fi
if wants ppc; then
	for t in gcc as ld nm dyldinfo; do
		[ -x "$PPC_PREFIX/bin/powerpc-apple-darwin8-$t" ] ||
			{ echo "inputs: no ppc $t under PPC_PREFIX=$PPC_PREFIX (BUILD_GCC=1 tests/mldr/macos/probes/toolchain/run.sh builds it)"; exit 2; }
	done
fi
# only the default musl is fetched: a mistyped MUSL must not start a checkout in someone else's directory
if [ -n "${MUSL:-}" ] && [ ! -d "$MUSL/src" ]; then echo "inputs: MUSL=$MUSL is not a musl checkout"; exit 2; fi
[ -n "${MUSL:-}" ] && MUSL="$(cd "$MUSL" && pwd)" || MUSL="$B/musl"
mkdir -p "$L" || exit 2

# The harnesses take many overrides (OUT, EXT, FEX_OUT, PPC_OUT, SKIP_BUILD, *_SRC...) that would move an output or build
# another source, so they get this environment only. DYLD_OUT is left to its default, the same place: macOS drops DYLD_*
# variables when a system binary such as /bin/bash starts.
ENVV=(HOME="${HOME:-/}" PATH="$PATH" TMPDIR="${TMPDIR:-/tmp}" JOBS="${JOBS:-4}" MUSL="$MUSL" LD64="$LD64" PPC_PREFIX="$PPC_PREFIX"
	PREBUILT_DYLD_DIR="$B/dyld/out")
for v in USER LANG LC_ALL DEVELOPER_DIR DOLPHIN_PPC_SRC http_proxy https_proxy no_proxy ALL_PROXY; do [ -z "${!v:-}" ] || ENVV+=("$v=${!v}"); done

# step NAME CMD...: the log is build-macos/inputs-logs/NAME.log; returns 1 on failure
step() {
	local name="$1" t0=$SECONDS rc free; shift
	free="$(df -k "$B" | awk 'NR == 2 { print int($4 / 1048576) }')"
	[ "$free" -ge "$MIN" ] || { echo "inputs: STOP before $name: $free GiB free, below MIN_FREE_GIB=$MIN"; exit 2; }
	env -i "${ENVV[@]}" "$@" > "$L/$name.log" 2>&1; rc=$?
	if [ "$rc" = 0 ]; then echo "inputs: ok   $name ($((SECONDS - t0)) s)"; ok=$((ok + 1)); return 0; fi
	echo "inputs: FAIL $name (status $rc, $((SECONDS - t0)) s): $(tail -1 "$L/$name.log")"; bad=$((bad + 1)); return 1
}
notrun() { local need="$1" n; shift; for n in "$@"; do echo "inputs: SKIP $n (needs $need)"; skipped=$((skipped + 1)); done; }

[ -d "$MUSL/src" ] || step musl bash "$S/macos/libsystem/libc/fetch.sh" "$MUSL" || exit 1
if wants arm64; then
	# run.sh's suites (libc.sh among them) only test the dyld that mach_m6.sh needs, so their failure does not stop it
	if step dyld bash "$S/macos/dyld-port/build.sh"; then
		record_engines "$B" dyld/out/test/launch dyld/out/test/dyld
		step arm64-guests env SKIP_BUILD=1 bash "$S/macos/dyld-port/run.sh"
		step arm64-vchroot bash "$T/mach_m6.sh"
	else notrun dyld arm64-guests arm64-vchroot; fi
fi
if wants x86_64 || wants i386; then
	fex=1; if step fex env BUILD_ONLY=1 bash "$S/emu/fex/macos/run.sh"; then record_engines "$B" fex/fex_host; else fex=0; fi # fex/fex_host
	for a in x86_64 i386; do
		wants "$a" || continue
		[ "$fex" = 1 ] || { notrun fex "$a-guest" "$a-libc" "$a-corpus" "$a-multidylib"; continue; }
		g=i386guest; [ "$a" = i386 ] || g=x86guest
		step "$a-guest" bash "$T/$g/run.sh"
		step "$a-libc" bash "$T/${a}_libc.sh"
		step "$a-corpus" bash "$T/${a}_cli_corpus.sh"
		step "$a-multidylib" bash "$T/${a}_multidylib.sh"
	done
fi
if wants ppc; then
	if step ppc-guest bash "$T/ppcguest/run.sh"; then record_engines "$B" ppc/build/ppcg_host; fi # also builds ppc/build/ppcg_host
	if [ -x "$B/ppc/build/ppcg_host" ]; then
		step ppc-libc bash "$T/ppc_libc.sh"
		step ppc-corpus bash "$T/ppc_cli_corpus.sh"
		step ppc-multidylib bash "$T/ppc_multidylib.sh"
	else notrun ppc-guest ppc-libc ppc-corpus ppc-multidylib; fi
fi
echo "inputs: $ok ok, $bad fail, $skipped not run$([ "$bad" = 0 ] || echo "; logs in $L")"
[ "$bad" = 0 ]
