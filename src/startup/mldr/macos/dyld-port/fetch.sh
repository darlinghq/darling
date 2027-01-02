#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Fetches the pinned Darling sources the dyld port reads into EXT/<name> at exact commits (blobless, sparse); none is executed.
# Usage: fetch.sh EXT. A re-run only compares HEAD with the pin (it does not re-hash the tree) and refreshes the sparse paths of a
# checkout it made sparse; a full checkout at the pin is left as it is. A shared tree (shared_cache.sh) is only verified.
set -euo pipefail
EXT="${1:?usage: fetch.sh EXT}"
BASE=https://github.com/darlinghq
. "$(dirname "${BASH_SOURCE[0]}")/../libsystem/libc/shared_cache.sh"

# name repo sha paths... (paths are sparse-checkout patterns; none means the whole tree)
fetch_at() {
	local name="$1" repo="$2" sha="$3"; shift 3
	local d="$EXT/$name"
	if shared_root "$d" > /dev/null; then
		shared_verify "$d" "$sha" "$@" || exit 1
		echo "ok $name $sha"; return
	fi
	if [ -d "$d/.git" ] && [ "$(git -C "$d" rev-parse HEAD 2>/dev/null)" = "$sha" ]; then
		# refresh only a checkout this script made sparse (the path list may have grown); a full checkout is a superset that other
		# trees build from, so it is never narrowed
		if [ "$#" -gt 0 ] && [ "$(git -C "$d" config --bool core.sparseCheckout 2>/dev/null)" = true ]; then
			git -C "$d" sparse-checkout set --no-cone "$@"
		fi
		echo "ok $name $sha"; return
	fi
	[ ! -e "$d" ] || { echo "FAIL: $d exists but is not at $sha; move it away"; exit 1; }
	[ ! -e "$d.partial" ] || { echo "FAIL: $d.partial is left from an interrupted fetch; move it away"; exit 1; }
	mkdir -p "$d.partial"
	git -C "$d.partial" init -q
	git -C "$d.partial" remote add origin "$BASE/$repo.git"
	if [ "$#" -gt 0 ]; then git -C "$d.partial" sparse-checkout set --no-cone "$@"; fi
	git -C "$d.partial" fetch -q --depth 1 --filter=blob:none origin "$sha"
	git -C "$d.partial" checkout -q --detach FETCH_HEAD
	[ "$(git -C "$d.partial" rev-parse HEAD)" = "$sha" ] || { echo "FAIL: $name is not at $sha"; exit 1; }
	mv "$d.partial" "$d"
	echo "fetched $name $sha"
}

# FETCH_SH_LIB=1: sourced for fetch_at only (tests/mldr/macos/fetch_sparse.sh)
[ "${FETCH_SH_LIB:-0}" = 1 ] && return 0
shared_root "$EXT" > /dev/null || mkdir -p "$EXT"
fetch_at dyld darling-dyld 94acd89299a124d630e202bb9b9d7e0c204d5306
fetch_at xnu darling-xnu 88f3e1a5f9b24614e04d465d9144d535de4544e6 \
	/bsd /osfmk /libkern /libsyscall /EXTERNAL_HEADERS /pexpert /gen /darling/src/libsystem_kernel
fetch_at libplatform darling-libplatform d5342b321359e4f4a45aa6415b626e807419201f
fetch_at libcxxabi darling-libcxxabi 8c786fcaf0847348bb81ae78cc9aae586a202710
fetch_at libunwind darling-libunwind dc0d2ed79370de632b6ef56e3719dc2b355dadf8
fetch_at libcxx darling-libcxx df392543c42c6eb9e149331d1ed4c767f685d14e /include /src
fetch_at libc darling-Libc 522e7b8714283007e158591e97585c32cf074125 /include /libdarwin /os /gen /darwin /locale /stdtime /nls
fetch_at libpthread darling-libpthread 349491644e4a400592e6013a405f7592c2f574e2 /include /private
# the main thread of an x86_64 guest: the commit that the root's libsystem_pthread is built from, both use one struct pthread_s
if [ "${GUEST_ARCH:-arm64}" = x86_64 ]; then
	fetch_at libpthread-main darling-libpthread 795d382b718715fdac2e5c16ca3d5c11488fa6f9 /include /private /src /kern
	fetch_at libsystem darling-libsystem 1b0507057a4d0fc820a55be0f2274589aa67be22 /alloc_once_private.h
fi
fetch_at libdispatch darling-libdispatch 820e37e0e7937d8649e384bf5804f34365ae3646 /dispatch /os /private
fetch_at libmalloc darling-libmalloc 8a3279fa18b3f2ecc26996a13f2dcc5059c570a7 /include /private
fetch_at cctools darling-cctools 4939165c9e0b7ead460aebe4e9210f653103e60d /include
fetch_at architecture darling-architecture 48a4f981fa5e46116c2c481d068cf7de4ad192ce
fetch_at AvailabilityVersions darling-AvailabilityVersions e28c029a8fa46fa933cbf6d6d9a1c00978c5fad1
# Darling's own SDK header tree (symlinks into the submodules above) and its basic headers; sysroot.py resolves them
fetch_at darling darling 528cdac6907be47087bd49d6f2826b2bad7b89e9 /basic-headers /src/libm/include /src/libm/Source/*.h /src/libm/Source/ARM/*.h /src/libm/Source/architecture /src/libm/Source/Intel/*.h /src/sandbox/include /src/sandbox/*.h /Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include
