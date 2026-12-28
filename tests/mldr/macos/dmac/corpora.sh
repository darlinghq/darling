#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The CLI corpora (cli_corpus: text, scanf, getopt, getline, dirent and getdirentries64 utilities) as diff.sh cases:
# the guest through `dmac run --libsystem`, straight through its engine, and the host build of the same source.
# Guests, their libSystem and the host builds are what tests/mldr/macos/{x86_64,i386,ppc}_cli_corpus.sh leave behind
# (g/cli_corpus, g/cli_corpus_ref, lib/libSystem.B.dylib); the engines are the ones dmac finds under ENGINES. A missing
# input SKIPs with the script to run; REQUIRE turns a skip into FAIL.
# Env: ENGINES (also the default home of the inputs), CORPUS_X86_64, CORPUS_I386, CORPUS_PPC (another run's OUT),
# PPC_CORES (default "interpreter jit"), OUT, DMAC, REQUIRE.
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
ENGINES="${ENGINES:-$REPO/build-macos}"
D_OUT="${OUT:-$REPO/build-macos/dmac}/corpora"
DMAC="${DMAC:-$(env -u OUT "$REPO/src/startup/mldr/macos/dmac/build.sh" | tail -1)}"
[ -x "$DMAC" ] && DMAC="$(cd "$(dirname "$DMAC")" && pwd -P)/$(basename "$DMAC")" || { echo "FAIL: no dmac at $DMAC"; exit 2; }
mkdir -p "$D_OUT" && D_OUT="$(cd "$D_OUT" && pwd -P)" || { echo "FAIL: cannot create $D_OUT"; exit 2; }
[ ! -d "$ENGINES" ] || ENGINES="$(cd "$ENGINES" && pwd -P)" # the cases run in their own work dir
. "$HERE/diff.sh"
. "$HERE/host_engines.sh"

# the corpus scripts' own fixture recipe, taken from the arch's script so there is no second copy to keep in step
fixture() { # ARCH DIR
	local f; f="$(sed -n '/^make_fixtures() {/,/^}/p' "$HERE/../$1_cli_corpus.sh")"
	# its own bash: set -e is ignored in a subshell that && follows
	[ -n "$f" ] && /bin/bash -euc "$f"$'\nmake_fixtures "$1"' _ "$2" && [ -f "$2/stdin.txt" ] && [ -d "$2/many" ]
}

# corpus ARCH DIR ENGINE MODE_ARGS... (the direct command prefix, minus --libsystem)
corpus() {
	local arch="$1" d="$2" eng="$3"; shift 3
	local L="$d/lib/libSystem.B.dylib" FIX="$D_OUT/fixture-$arch" cores=(-) c
	[ "$arch" = ppc ] && read -r -a cores <<< "${PPC_CORES:-interpreter jit}"
	fixture "$arch" "$FIX" || { echo "FAIL: $arch: no fixture from make_fixtures in ${arch}_cli_corpus.sh"; D_BAD=$((D_BAD + 1)); return; }
	for c in "${cores[@]}"; do
		local tag="$arch" env=(PATH=/usr/bin:/bin LC_ALL=C TZ=UTC)
		# DARWIN_PPC_INTERPRETED_HITS=0: translate a block on its first run, as ppc_cli_corpus.sh does
		[ "$c" = - ] || { tag="$arch.$c"; env+=(DARLING_PPC_CORE="$c" DARWIN_PPC_INTERPRETED_HITS=0); }
		D_STATUS=0; D_REF="$d/g/cli_corpus_ref"; D_FIXTURE="$FIX"; D_STDIN="$FIX/stdin.txt"; D_ENV=("${env[@]}")
		D_OPTS=(--libsystem "$L"); D_DIRECT=("$eng" "$@" --libsystem "$L"); dcase "$tag.corpus" "$d/g/cli_corpus" corpus @W@
		D_STATUS=0; D_REF="$d/g/cli_corpus_ref"; D_FIXTURE="$FIX"; D_ENV=("${env[@]}")
		D_OPTS=(--libsystem "$L"); D_DIRECT=("$eng" "$@" --libsystem "$L"); dcase "$tag.gdir" "$d/g/cli_corpus" gdir @W@/many
	done
}
arch_dir() { # ARCH DIR ENGINE MODE_ARGS...
	local arch="$1" d="$2" eng="$3" why; shift 3
	if why="$(no_engine "$arch")"; then dskip "$arch" "$why"
	elif [ "$arch" = "$HOST_ARCH" ]; then dskip "$arch" "no $arch guest dyld is built yet"
	elif [ ! -x "$eng" ]; then dskip "$arch" "no engine $eng (tests/mldr/macos/dmac/inputs.sh $arch)"
	elif [ ! -f "$d/g/cli_corpus" ] || [ ! -f "$d/g/cli_corpus_ref" ] || [ ! -f "$d/lib/libSystem.B.dylib" ]; then
		dskip "$arch" "tests/mldr/macos/${arch}_cli_corpus.sh (OUT=$d)"
	else corpus "$arch" "$(cd "$d" && pwd -P)" "$eng" "$@"; fi
}
FEX="$ENGINES/fex/fex_host"
arch_dir x86_64 "${CORPUS_X86_64:-$ENGINES/tests/x86_64_cli_corpus}" "$FEX" --mode x86_64
arch_dir i386 "${CORPUS_I386:-$ENGINES/tests/i386_cli_corpus}" "$FEX" --mode i386
arch_dir ppc "${CORPUS_PPC:-$ENGINES/ppc_cli_corpus}" "$ENGINES/ppc/build/ppcg_host"

dsummary
