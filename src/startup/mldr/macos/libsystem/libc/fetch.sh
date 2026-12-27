#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Fetches musl (MIT) at the pinned tag commit into DIR; nothing is vendored. Usage: fetch.sh DIR. A re-run checks HEAD and a clean tree.
# A shared tree (shared_cache.sh) is only verified.
set -euo pipefail
DIR="${1:?usage: fetch.sh DIR}"
SHA=0784374d561435f7c787a555aeab8ede699ed298 # musl v1.2.5
URL=https://git.musl-libc.org/git/musl
. "$(dirname "${BASH_SOURCE[0]}")/shared_cache.sh"
if shared_root "$DIR" > /dev/null; then
	shared_verify "$DIR" "$SHA" || exit 1
	changes="$(GIT_NO_LAZY_FETCH=1 git --no-optional-locks -C "$DIR" status --porcelain -- . ':(exclude).shared-cache')" && [ -z "$changes" ] ||
		{ shared_fail "$DIR" "has local changes"; exit 1; }
	echo "ok musl $SHA"; exit 0
fi
if [ -d "$DIR/.git" ]; then
	[ "$(git -C "$DIR" rev-parse HEAD 2> /dev/null)" = "$SHA" ] || { echo "FAIL: $DIR is not at $SHA; move it away"; exit 1; }
	[ -z "$(git -C "$DIR" status --porcelain)" ] || { echo "FAIL: $DIR has local changes; the build needs the pristine tree"; exit 1; }
	echo "ok musl $SHA"; exit 0
fi
[ ! -e "$DIR" ] || [ -z "$(ls -A "$DIR")" ] || { echo "FAIL: $DIR exists but is not a musl checkout; move it away"; exit 1; }
mkdir -p "$(dirname "$DIR")"
TMP="$(mktemp -d "$DIR.partial.XXXXXX")" # unique, so parallel runs never share a half-fetched tree
trap '[ ! -d "$TMP" ] || rm -rf -- "$TMP"' EXIT # only the directory mktemp made above, whatever way this script ends
git -C "$TMP" init -q
git -C "$TMP" remote add origin "$URL"
git -C "$TMP" fetch -q --depth 1 origin "$SHA"
git -C "$TMP" checkout -q --detach FETCH_HEAD
[ "$(git -C "$TMP" rev-parse HEAD)" = "$SHA" ] || { echo "FAIL: musl is not at $SHA"; exit 1; }
if [ -e "$DIR" ]; then rmdir "$DIR"; fi # empty, checked above
mv "$TMP" "$DIR" || { echo "FAIL: another run fetched $DIR first"; exit 1; }
echo "fetched musl $SHA"
