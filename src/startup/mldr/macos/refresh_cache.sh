#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The one way to update a shared cache (a directory marked .shared-cache that holds dyld-ext/ and musl/).
# Usage: refresh_cache.sh DIR            lift the write protection, run the fetch scripts, protect again
#        refresh_cache.sh --protect DIR  mark DIR as shared and remove write permission; fetches nothing
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
. "$HERE/libsystem/libc/shared_cache.sh"
usage() { echo "usage: refresh_cache.sh [--protect] DIR" >&2; exit 2; }
die() { echo "FAIL: $*" >&2; exit 2; }
mode=refresh
[ "${1:-}" != --protect ] || { mode=protect; shift; }
[ "$#" = 1 ] && [ -n "$1" ] && [ -d "$1" ] || usage
DIR="$(cd -P "$1" && pwd -P)"
# A mistyped argument must not strip write permission from a home or a system tree. -ef compares the directories themselves,
# so another spelling of one does not get through; a cache also has to hold what this script updates.
[ -n "${HOME:-}" ] && home="$(cd -P "$HOME" 2> /dev/null && pwd -P)" || die "HOME names no directory, so the home directory cannot be ruled out"
for h in "$home" "/System/Volumes/Data$home"; do
	while :; do
		[ ! "$DIR" -ef "$h" ] || die "$DIR is not a cache directory: it is the home directory or holds it"
		[ "$h" != / ] || break
		h="${h%/*}"; h="${h:-/}"
	done
done
[ -d "$DIR/dyld-ext" ] || [ -d "$DIR/musl" ] || die "$DIR is not a cache directory: it holds neither dyld-ext/ nor musl/"
[ "$mode" = protect ] || [ -f "$DIR/.shared-cache" ] || die "$DIR has no .shared-cache marker; refresh_cache.sh --protect DIR makes it a shared cache"
# one at a time: a second run would protect the cache again under the first one's feet. The lock is beside DIR, not in it.
exec 9>> "$DIR.refresh-lock"
lockf -s -t 0 9 || die "could not take the lock $DIR.refresh-lock (is another refresh running?); nothing was changed"
if [ "$mode" = protect ]; then
	trap '' HUP INT TERM
	[ -e "$DIR/.shared-cache" ] || : > "$DIR/.shared-cache"
	chmod -R a-w "$DIR"
	echo "protected $DIR"
	exit 0
fi
# Set before the chmod, so that a failure or a signal at any later point still protects the cache again; further signals are
# ignored from the first one on, so that they cannot stop that. After SIGKILL the cache stays writable: run this again.
trap 'trap "" HUP INT TERM; chmod -R a-w "$DIR"' EXIT
trap 'trap "" HUP INT TERM; exit 129' HUP
trap 'trap "" HUP INT TERM; exit 130' INT
trap 'trap "" HUP INT TERM; exit 143' TERM
chmod -R u+w "$DIR"
export SHARED_CACHE_REFRESH="$DIR" # the marker stays in place: everyone else keeps treating DIR as shared
"$HERE/dyld-port/fetch.sh" "$DIR/dyld-ext"
"$HERE/libsystem/libc/fetch.sh" "$DIR/musl"
echo "refreshed $DIR"
