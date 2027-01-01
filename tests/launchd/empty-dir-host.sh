#!/bin/sh
# Usage: sh tests/launchd/empty-dir-host.sh SOURCE_DIR fake|mounts [HOST_CC]
# CTest registers these as launchctl_empty_dir and launchctl_empty_dir_mounts.
# CC_FOR_BUILD selects a host compiler executable, overriding HOST_CC and cc.
set -efu

if [ "$#" -lt 2 ] || [ "$#" -gt 3 ]; then
	echo "Usage: $0 SOURCE_DIR fake|mounts [HOST_CC]" >&2
	exit 2
fi
src=$(CDPATH= cd "$1" && pwd)
cc=${CC_FOR_BUILD:-${3:-cc}}

work=$(mktemp -d "${TMPDIR:-/tmp}/darling-empty-dir-host.XXXXXX")
trap 'rm -f "$work/empty_dir"; rmdir "$work"' 0
trap 'exit 2' HUP INT TERM

"$cc" -std=c99 -Wall -Wextra -Werror ${CFLAGS_FOR_BUILD:-} -I"$src/src/launchd/support" \
	"$src/tests/launchd/empty_dir.c" -o "$work/empty_dir"
"$work/empty_dir" "$2"
