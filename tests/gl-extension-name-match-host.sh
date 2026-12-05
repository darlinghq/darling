#!/bin/sh
set -efu

if [ "$#" -ne 2 ]; then
	echo "Usage: $0 SOURCE_DIR HOST_CC" >&2
	exit 2
fi

src=$(CDPATH= cd "$1" && pwd)
cc=${CC_FOR_BUILD:-$2}
work=$(mktemp -d "${TMPDIR:-/tmp}/darling-gl-extension-test.XXXXXX")
trap 'rm -rf "$work"' 0
trap 'exit 2' HUP INT TERM

"$cc" -std=c99 -Wall -Wextra -Werror ${CFLAGS_FOR_BUILD:-} \
	"$src/tests/gl-extension-name-match.c" -o "$work/gl-extension-name-match"
"$work/gl-extension-name-match"
