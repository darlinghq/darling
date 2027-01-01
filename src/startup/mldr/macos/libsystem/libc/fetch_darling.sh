#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Fetches the stdtime sources of Darling's Libc at a pinned commit into DIR (blobless, sparse); nothing is vendored.
# Usage: fetch_darling.sh DIR. An existing checkout is only read: HEAD and the stdtime files are checked.
set -euo pipefail
unset $(git rev-parse --local-env-vars) # a git hook exports GIT_DIR, which would override -C; also drops GIT_CONFIG_*
DIR="${1:?usage: fetch_darling.sh DIR}"
SHA=522e7b8714283007e158591e97585c32cf074125 # darlinghq/darling-Libc
URL=https://github.com/darlinghq/darling-Libc.git
check() { # an existing checkout is only read; ends the script
	[ "$(git -C "$DIR" rev-parse HEAD 2> /dev/null)" = "$SHA" ] || { echo "FAIL: $DIR is not at $SHA; move it away"; exit 1; }
	# --no-optional-locks: a shared checkout must not have its index rewritten by a status
	changed="$(git --no-optional-locks -C "$DIR" status --porcelain --untracked-files=normal -- stdtime)" || { echo "FAIL: cannot read $DIR"; exit 1; }
	[ -z "$changed" ] && [ -f "$DIR/stdtime/FreeBSD/localtime.c" ] || { echo "FAIL: $DIR/stdtime differs from $SHA"; exit 1; }
	echo "ok darling-Libc $SHA"; exit 0
}
[ ! -d "$DIR/.git" ] || check
[ ! -e "$DIR" ] || [ -z "$(ls -A "$DIR")" ] || { [ ! -d "$DIR/.git" ] || check; echo "FAIL: $DIR exists but is not a darling-Libc checkout; move it away"; exit 1; }
mkdir -p "$(dirname "$DIR")"
TMP="$(mktemp -d "$DIR.partial.XXXXXX")" # unique, so parallel runs never share a half-fetched tree
trap '[ ! -d "$TMP" ] || rm -rf -- "$TMP"' EXIT # only the directory mktemp made above, whatever way this script ends
git -C "$TMP" init -q
git -C "$TMP" remote add origin "$URL"
git -C "$TMP" sparse-checkout set stdtime/FreeBSD
git -C "$TMP" fetch -q --depth 1 --filter=blob:none origin "$SHA"
git -C "$TMP" checkout -q --detach FETCH_HEAD
[ "$(git -C "$TMP" rev-parse HEAD)" = "$SHA" ] || { echo "FAIL: darling-Libc is not at $SHA"; exit 1; }
# rename, not mv, which would move our tree inside one that appeared meanwhile. It fails on a tree another run installed: use that
perl -e 'rename $ARGV[0], $ARGV[1] or exit 1' "$TMP" "$DIR" || check
echo "fetched darling-Libc $SHA"
