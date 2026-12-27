#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Fetches the pinned objc4, corefoundation, and libdispatch sources into EXT/<name> at exact submodule SHAs (blobless); none is vendored or executed.
# Usage: fetch.sh EXT. A shared tree (shared_cache.sh) is only verified.
set -euo pipefail
EXT="${1:?usage: fetch.sh EXT}"
BASE=https://github.com/darlinghq
. "$(dirname "${BASH_SOURCE[0]}")/../../../../../src/startup/mldr/macos/libsystem/libc/shared_cache.sh"
SHARED_HINT="Use a tree of your own; refresh_cache.sh does not update these sources."

fetch_at() {
	local name="$1" repo="$2" sha="$3"
	local d="$EXT/$name"
	if shared_root "$d" > /dev/null; then
		shared_verify "$d" "$sha" || exit 1
		echo "ok $name $sha"; return
	fi
	if [ -d "$d/.git" ] && [ "$(git -C "$d" rev-parse HEAD 2>/dev/null)" = "$sha" ]; then
		echo "ok $name $sha"; return
	fi
	[ ! -e "$d" ] && [ ! -L "$d" ] || { echo "FAIL: $d exists but is not at $sha; move it away" >&2; exit 1; }
	[ ! -e "$d.partial" ] && [ ! -L "$d.partial" ] || { echo "FAIL: $d.partial is left from an interrupted fetch; move it away" >&2; exit 1; }
	mkdir -p "$d.partial"
	git -C "$d.partial" init -q
	git -C "$d.partial" remote add origin "$BASE/$repo.git"
	git -C "$d.partial" fetch -q --depth 1 --filter=blob:none origin "$sha"
	git -C "$d.partial" checkout -q --detach FETCH_HEAD
	[ "$(git -C "$d.partial" rev-parse HEAD)" = "$sha" ] || { echo "FAIL: $name is not at $sha" >&2; exit 1; }
	mv "$d.partial" "$d"
	echo "fetched $name $sha"
}

shared_root "$EXT" > /dev/null || mkdir -p "$EXT"
fetch_at objc4 darling-objc4 11996c1189794c94a49f8ecb96adcc18ade75ee3
fetch_at corefoundation darling-corefoundation 835e4019d27273fb5787a937e56365ee606fdd25
fetch_at libdispatch darling-libdispatch 820e37e0e7937d8649e384bf5804f34365ae3646
