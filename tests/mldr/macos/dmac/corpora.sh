#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The CLI corpora (cli_corpus: text, scanf, getopt, getline, dirent and getdirentries64 utilities) as diff.sh cases:
# the guest through `dmac run --libsystem`, straight through its engine, and the host build of the same source.
# The corpora are built by tests/mldr/macos/{x86_64,i386,ppc}_cli_corpus.sh, which this stack does not hold yet, so each
# arch takes a directory from CORPUS_X86_64 / CORPUS_I386 / CORPUS_PPC holding g/cli_corpus, g/cli_corpus_ref,
# lib/libSystem.B.dylib and that run's own engine (host/fex_host or ppc/build/ppcg_host: the corpora need its
# getdirentries64 and rename support). An unset or incomplete directory SKIPs; REQUIRE turns a skip into FAIL.
# Env: CORPUS_X86_64, CORPUS_I386, CORPUS_PPC, PPC_CORES (default "interpreter jit"), OUT, DMAC, REQUIRE.
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
D_OUT="${OUT:-$REPO/build-macos/dmac}/corpora"
DMAC="${DMAC:-$(env -u OUT "$REPO/src/startup/mldr/macos/dmac/build.sh" | tail -1)}"
[ -x "$DMAC" ] && DMAC="$(cd "$(dirname "$DMAC")" && pwd -P)/$(basename "$DMAC")" || { echo "FAIL: no dmac at $DMAC"; exit 2; }
mkdir -p "$D_OUT" && D_OUT="$(cd "$D_OUT" && pwd -P)" || { echo "FAIL: cannot create $D_OUT"; exit 2; }
ENGINES=""
. "$HERE/diff.sh"
. "$HERE/host_engines.sh"

# The corpus scripts' fixture (make_fixtures in {i386,x86_64,ppc}_cli_corpus.sh, identical in all three); keep in step
# until those scripts and this harness share a stack.
FIX="$D_OUT/fixture"
rm -rf "$FIX"; mkdir -p "$FIX/tree/sub/deep" "$FIX/tree/empty" "$FIX/many"
{
	printf 'Zebra apple\nERR:disk timeout\nalpha Beta\tgamma\n\nERR:net reset code42\nmiddle '
	printf 'x%.0s' $(seq 256); printf '\nLastNoNewline'
} > "$FIX/sample.txt"
printf 'record_alpha 42 -17 3.125\n' > "$FIX/scan.txt"
printf 'stdin_tok 99 12.5\n' > "$FIX/stdin.txt"
printf 'root-file-payload\n' > "$FIX/tree/a_root.txt"
printf 'sub-file-123\n' > "$FIX/tree/sub/b_sub.txt"
printf 'deep-entry\n' > "$FIX/tree/sub/deep/c_deep.txt"
ln -s a_root.txt "$FIX/tree/link_to_root"
for i in $(seq 0 39); do printf 'x' > "$FIX/many/entry_$(printf '%02d' "$i")_padding_name"; done

# corpus ARCH DIR ENGINE_REL MODE_ARGS... (the direct command prefix, minus --libsystem)
corpus() {
	local arch="$1" d="$2" rel="$3"; shift 3
	local L="$d/lib/libSystem.B.dylib" eng="$D_OUT/engines-$arch" cores=(-) c
	[ "$arch" = ppc ] && read -r -a cores <<< "${PPC_CORES:-interpreter jit}"
	# dmac finds an engine by its layout under --engines; point that layout at the corpus run's engine
	rm -rf "$eng"; mkdir -p "$eng/fex" "$eng/ppc/build"
	ln -s "$d/$rel" "$eng/$([ "$arch" = ppc ] && echo ppc/build/ppcg_host || echo fex/fex_host)"
	ENGINES="$eng"
	for c in "${cores[@]}"; do
		local tag="$arch" env=(PATH=/usr/bin:/bin LC_ALL=C TZ=UTC)
		# DARWIN_PPC_INTERPRETED_HITS=0: translate a block on its first run, as ppc_cli_corpus.sh does
		[ "$c" = - ] || { tag="$arch.$c"; env+=(DARLING_PPC_CORE="$c" DARWIN_PPC_INTERPRETED_HITS=0); }
		D_STATUS=0; D_REF="$d/g/cli_corpus_ref"; D_FIXTURE="$FIX"; D_STDIN="$FIX/stdin.txt"; D_ENV=("${env[@]}")
		D_OPTS=(--libsystem "$L"); D_DIRECT=("$d/$rel" "$@" --libsystem "$L"); dcase "$tag.corpus" "$d/g/cli_corpus" corpus @W@
		D_STATUS=0; D_REF="$d/g/cli_corpus_ref"; D_FIXTURE="$FIX"; D_ENV=("${env[@]}")
		D_OPTS=(--libsystem "$L"); D_DIRECT=("$d/$rel" "$@" --libsystem "$L"); dcase "$tag.gdir" "$d/g/cli_corpus" gdir @W@/many
	done
}
arch_dir() { # ARCH VAR ENGINE_REL MODE_ARGS...
	local arch="$1" var="$2" d="${!2:-}" rel="$3" why; shift 3
	if why="$(no_engine "$arch")"; then dskip "$arch" "$why"
	elif [ "$arch" = "$HOST_ARCH" ]; then dskip "$arch" "no $arch guest dyld is built yet"
	elif [ -z "$d" ]; then dskip "$arch" "set $var to a ${arch}_cli_corpus.sh output dir"
	elif [ ! -f "$d/g/cli_corpus" ] || [ ! -f "$d/g/cli_corpus_ref" ] || [ ! -f "$d/lib/libSystem.B.dylib" ] || [ ! -x "$d/$rel" ]; then
		dskip "$arch" "$var=$d lacks g/cli_corpus, g/cli_corpus_ref, lib/libSystem.B.dylib or $rel"
	else corpus "$arch" "$(cd "$d" && pwd -P)" "$rel" "$@"; fi
}
arch_dir x86_64 CORPUS_X86_64 host/fex_host --mode x86_64
arch_dir i386 CORPUS_I386 host/fex_host --mode i386
arch_dir ppc CORPUS_PPC ppc/build/ppcg_host

dsummary
