#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Fetches darlinghq/darling-objc4 at the pinned commit into DIR (never vendored). A re-run only checks HEAD against the pin.
# Usage: fetch.sh DIR
set -euo pipefail
DIR="${1:?usage: fetch.sh DIR}"
SHA=1715c38c0cabf74d5931fe1d8434974afc1be0d0
URL=https://github.com/darlinghq/darling-objc4.git
if [ -d "$DIR/.git" ]; then
	[ "$(git -C "$DIR" rev-parse HEAD)" = "$SHA" ] || { echo "FAIL: $DIR is not at $SHA; move it away" >&2; exit 1; }
	echo "ok darling-objc4 $SHA"; exit 0
fi
[ ! -e "$DIR" ] || [ -z "$(ls -A "$DIR")" ] || { echo "FAIL: $DIR exists and is not a checkout" >&2; exit 1; }
[ ! -e "$DIR.partial" ] || { echo "FAIL: $DIR.partial is left from an interrupted fetch; move it away" >&2; exit 1; }
mkdir -p "$DIR.partial"
git -C "$DIR.partial" init -q
git -C "$DIR.partial" remote add origin "$URL"
git -C "$DIR.partial" fetch -q --depth 1 origin "$SHA"
git -C "$DIR.partial" checkout -q --detach FETCH_HEAD
[ "$(git -C "$DIR.partial" rev-parse HEAD)" = "$SHA" ] || { echo "FAIL: darling-objc4 is not at $SHA" >&2; exit 1; }
rmdir "$DIR" 2> /dev/null || true
mv "$DIR.partial" "$DIR"
echo "fetched darling-objc4 $SHA"
