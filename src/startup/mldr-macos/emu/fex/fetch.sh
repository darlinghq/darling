#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# fetch the pinned Zagrios/FEX fork and its 4 bundled externals by exact commit. Usage: fetch.sh SRC_DIR STAMP (SRC_DIR must not exist).
# Nothing fetched is executed; no git submodule command; STAMP is written to SRC_DIR/.fetched before the final rename.
set -euo pipefail
SRC="${1:?usage: fetch.sh SRC_DIR STAMP}"
STAMP="${2:?usage: fetch.sh SRC_DIR STAMP}"
FORK_URL=https://github.com/Zagrios/FEX.git
FORK_PIN=ea5cd565957966dd12e8404cd955861b459e332f
[ ! -e "$SRC" ] && [ ! -e "$SRC.partial" ] || { echo "FAIL: $SRC or $SRC.partial exists; move it away"; exit 1; }

fetch_at() { # dir url sha
	mkdir -p "$1"
	git -C "$1" init -q
	git -C "$1" remote add origin "$2"
	git -C "$1" fetch -q --depth 1 origin "$3"
	git -C "$1" checkout -q --detach FETCH_HEAD
	[ "$(git -C "$1" rev-parse HEAD)" = "$3" ] || { echo "FAIL: $1 is not at $3"; exit 1; }
}

P="$SRC.partial"
fetch_at "$P" "$FORK_URL" "$FORK_PIN"
# externals this FEXCore-only Darwin build compiles (names, urls from the fork's .gitmodules); SHAs are read from its tree.
# zydis, vixl, rpmalloc, Catch2 and tracy are off by default here and not fetched.
for pair in unordered_dense=https://github.com/martinus/unordered_dense.git \
	xxhash=https://github.com/Cyan4973/xxHash.git \
	fmt=https://github.com/fmtlib/fmt.git \
	range-v3=https://github.com/ericniebler/range-v3.git; do
	name="${pair%%=*}"; url="${pair#*=}"
	sha="$(git -C "$P" ls-tree HEAD "External/$name" | awk '$2=="commit"{print $3}')"
	[ -n "$sha" ] || { echo "FAIL: no gitlink for $name"; exit 1; }
	rm -d "$P/External/$name" # empty placeholder dir created by checkout
	fetch_at "$P/External/$name" "$url" "$sha"
	echo "external $name $sha"
done
echo "$STAMP" >"$P/.fetched"
mv "$P" "$SRC"
