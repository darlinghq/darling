#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Sourced: darling_dir MUSL REPO prints where Darling's Libc is. DARLING_LIBC wins, then a tree already next to MUSL (maybe
# a shared cache, only read), else the build directory of REPO: nothing is ever fetched next to MUSL.
darling_dir() {
	local near
	near="$(dirname "$1")/darling-libc"
	if [ -n "${DARLING_LIBC:-}" ]; then echo "$DARLING_LIBC"
	elif [ -d "$near/.git" ]; then echo "$near"
	else echo "$(cd "$2" && pwd)/build-macos/darling-libc"; fi
}
