# SPDX-License-Identifier: GPL-3.0-only
# Sourced by inputs.sh (record_engines) and ci.sh (check_engines). inputs.sh writes, next to the engines it builds, one line
# per engine in BASE/engines-built.txt: path relative to BASE, the commit of REPO it was built from, "edits" when the
# engine sources differed from that commit, and the first 12 digits of the binary's SHA-256. A run for one
# arch leaves the lines of the others alone. ci.sh prints each engine it will use with its hash and recorded commit, and fails
# when that commit is known in REPO and the engine sources (src/startup/mldr except macos/dmac and *.md, and ppcg_host.c of the tests) differ between it
# and HEAD, unless ENGINES_STALE_OK=1. An engine without a record, or a binary that no longer matches it, only gets a warning.
ENGINE_FILES=(dyld/out/test/launch dyld/out/test/dyld fex/fex_host ppc/build/ppcg_host)
# ppcg_host is built from a file of the tests (emu/ppc/macos/CMakeLists.txt)
ENGINE_SRC=(src/startup/mldr tests/mldr/macos/ppcguest/ppcg_host.c ':(exclude)src/startup/mldr/macos/dmac' ':(exclude)*.md')
sha12() { shasum -a 256 "$1" | cut -c1-12; }

record_engines() { # BASE REL...: after a build that succeeded; needs REPO
	local base="$1" f c edits rec; shift; rec="$base/engines-built.txt"
	c="$(git -C "$REPO" rev-parse HEAD 2> /dev/null)" || c=unknown
	edits=clean; git -C "$REPO" diff --quiet HEAD -- "${ENGINE_SRC[@]}" 2> /dev/null || edits=edits
	for f in "$@"; do
		[ -f "$base/$f" ] || continue
		{ awk -F'\t' -v f="$f" '$1 != f' "$rec" 2> /dev/null; printf '%s\t%s\t%s\t%s\n' "$f" "$c" "$edits" "$(sha12 "$base/$f")"; } > "$rec.$$" && mv "$rec.$$" "$rec"
	done
}

check_engines() { # needs REPO and ENGINES; returns 1 for an engine built from other sources than HEAD has
	local rec="$ENGINES/engines-built.txt" f p sha line c edits note bad=0
	for f in "${ENGINE_FILES[@]}"; do
		p="$ENGINES/$f"; [ -f "$p" ] || { echo "ci: engine $f: not built"; continue; }
		sha="$(sha12 "$p")"
		line="$(awk -F'\t' -v f="$f" '$1 == f && $4 == "'"$sha"'" { l = $0 } END { print l }' "$rec" 2> /dev/null)"
		if [ -z "$line" ]; then echo "ci: engine $p sha256 $sha commit: not recorded (WARNING: inputs.sh did not build this file, or it changed since)"; continue; fi
		c="$(echo "$line" | cut -f2)"; edits="$(echo "$line" | cut -f3)"; note=""
		[ "$edits" != edits ] || note=" (WARNING: built with local edits to the engine sources)"
		echo "ci: engine $p sha256 $sha commit $c$note"
		if git -C "$REPO" cat-file -e "$c^{commit}" 2> /dev/null && ! git -C "$REPO" diff --quiet "$c" HEAD -- "${ENGINE_SRC[@]}"; then
			echo "ci: STALE engine $f: built from ${c:0:12}, but the engine sources (src/startup/mldr without macos/dmac and *.md, and ppcg_host.c) differ from HEAD $(git -C "$REPO" rev-parse --short=12 HEAD); rebuild with inputs.sh, or set ENGINES_STALE_OK=1 to test with it anyway"
			[ "${ENGINES_STALE_OK:-}" = 1 ] || bad=1
		fi
	done
	return $bad
}
