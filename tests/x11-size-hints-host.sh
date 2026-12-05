#!/bin/sh
set -efu

if [ "$#" -ne 2 ]; then
	echo "Usage: $0 SOURCE_DIR HOST_CC" >&2
	exit 2
fi

src=$(CDPATH= cd "$1" && pwd)
cc=${CC_FOR_BUILD:-$2}
work=$(mktemp -d "${TMPDIR:-/tmp}/darling-x11-size-hints.XXXXXX")
trap 'rm -rf "$work"' 0
trap 'exit 2' HUP INT TERM

"$cc" -std=c11 -Wall -Wextra -Werror ${CFLAGS_FOR_BUILD:-} \
	-I"$src/src/external/cocotron/AppKit/X11.backend" \
	"$src/tests/src/x11_size_hint_conversion.c" -lm \
	-o "$work/x11-size-hints"
"$work/x11-size-hints"
