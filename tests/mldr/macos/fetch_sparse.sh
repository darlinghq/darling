#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# dyld-port/fetch.sh must never narrow a full checkout at the pin (other trees build from it), and must still refresh the
# patterns of a checkout it made sparse. Offline: clones a local FULL checkout of darling-libdispatch at the pin (fetch.sh's own
# checkout is sparse and blobless, so it cannot be the source).
# Usage: fetch_sparse.sh SRC  (SRC: a full, non-sparse git checkout of darling-libdispatch containing the pinned commit)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
FETCH="$REPO/src/startup/mldr/macos/dyld-port/fetch.sh"
SRC="${1:?usage: fetch_sparse.sh SRC (a full checkout of darling-libdispatch)}"
PIN="$(sed -n 's/^fetch_at libdispatch darling-libdispatch \([0-9a-f]\{40\}\) .*/\1/p' "$FETCH")"
[ -n "$PIN" ] || { echo "FAIL: no libdispatch pin in fetch.sh"; exit 2; }
git -C "$SRC" cat-file -e "$PIN^{commit}" 2> /dev/null || { echo "FAIL: $SRC has no commit $PIN"; exit 2; }
[ "$(git -C "$SRC" config --bool core.sparseCheckout || echo false)" != true ] && [ -d "$SRC/src" ] || { echo "FAIL: $SRC is not a full checkout"; exit 2; }
T="$REPO/build-macos/tests/fetch_sparse"
mkdir -p "$T"

# checkout NAME KIND: a fresh clone of SRC at the pin in $T/KIND/libdispatch, full or sparse (/dispatch only)
checkout() {
	local d="$T/$1/libdispatch"
	rm -rf "${T:?}/${1:?}" # this test's own scratch clone from a previous run
	# setup failures exit 2: inside an `if`/`||` caller set -e is off, and a failed setup must never read as a verdict
	git clone -q --no-checkout "$SRC" "$d" || { echo "FAIL: setup: clone"; exit 2; }
	[ "$2" = full ] || git -C "$d" sparse-checkout set --no-cone /dispatch || { echo "FAIL: setup: sparse"; exit 2; }
	git -C "$d" checkout -q --detach "$PIN" || { echo "FAIL: setup: checkout"; exit 2; }
	[ "$2" != full ] || [ -d "$d/src" ] || { echo "FAIL: setup: full clone has no src/"; exit 2; }
}
# run_fetch SCRIPT KIND: fetch_at from SCRIPT on $T/KIND, with fetch.sh's own libdispatch patterns
run_fetch() {
	( EXT="$T/$2"; FETCH_SH_LIB=1; . "$1" "$EXT"; fetch_at libdispatch darling-libdispatch "$PIN" /dispatch /os /private ) > /dev/null ||
		{ echo "FAIL: setup: fetch_at itself failed"; exit 2; }
}
full_stays_full() { # SCRIPT
	checkout full full
	run_fetch "$1" full
	[ -d "$T/full/libdispatch/src" ] && [ "$(git -C "$T/full/libdispatch" config --bool core.sparseCheckout || echo false)" != true ]
}

full_stays_full "$FETCH" || { echo "FAIL: fetch.sh narrowed a full checkout"; exit 1; }
echo "ok: a full checkout at the pin keeps src/ and stays non-sparse"

checkout sparse sparse
[ ! -d "$T/sparse/libdispatch/os" ] || { echo "FAIL: setup: sparse checkout already has os/"; exit 1; }
run_fetch "$FETCH" sparse
[ -d "$T/sparse/libdispatch/os" ] && [ ! -d "$T/sparse/libdispatch/src" ] || { echo "FAIL: fetch.sh did not refresh its own sparse patterns"; exit 1; }
echo "ok: a sparse checkout gets the grown pattern list (os/ added, src/ still absent)"

# regression: the pre-fix fetch.sh (unconditional sparse-checkout set on reuse) must fail the first check
mkdir -p "$T/dyld-port" "$T/libsystem/libc" # the copy sources shared_cache.sh relative to itself
cp "$REPO/src/startup/mldr/macos/libsystem/libc/shared_cache.sh" "$T/libsystem/libc/"
OLD="$T/dyld-port/fetch_old.sh"
sed 's/^\t\tif \[ "\$#" -gt 0 \] && \[ "\$(git -C "\$d" config --bool core.sparseCheckout 2>\/dev\/null)" = true \]; then$/\t\tif [ "$#" -gt 0 ]; then/' "$FETCH" > "$OLD"
cmp -s "$OLD" "$FETCH" && { echo "FAIL: regression probe changed nothing"; exit 6; }
if full_stays_full "$OLD"; then echo "FAIL: the unconditional sparse refresh was not caught"; exit 6; fi
echo "ok: the unconditional sparse refresh (the bug) is caught"
echo "fetch_sparse OK"
