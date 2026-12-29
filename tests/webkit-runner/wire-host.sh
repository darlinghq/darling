#!/bin/sh
#
# This file is part of Darling.
#
# Copyright (C) 2026 Lubos Dolezel
#
# Darling is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# Darling is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with Darling. If not, see <http://www.gnu.org/licenses/>.

# Usage: sh tests/webkit-runner/wire-host.sh SOURCE_DIR [HOST_CC]
# Builds and runs the host tests of the WebKit runner protocol: the wire format and the frame
# buffer arithmetic (wire-host.c), and the transport over a stand-in for Mach (channel-host.c).
# CTest: webkit_runner_wire.
# CC_FOR_BUILD overrides the compiler.
set -efu

if [ "$#" -lt 1 ] || [ "$#" -gt 2 ]; then
	echo "Usage: $0 SOURCE_DIR [HOST_CC]" >&2
	exit 2
fi
src=$(CDPATH= cd "$1" && pwd)
cc=${CC_FOR_BUILD:-${2:-cc}}
proto="$src/src/frameworks/WebKit/RunnerProtocol"

work=$(mktemp -d "${TMPDIR:-/tmp}/darling-wkr-wire.XXXXXX")
trap 'rm -rf "$work"' 0

"$cc" -std=c99 -Wall -Wextra -Werror -I"$proto" -o "$work/wire-host" \
	"$src/tests/webkit-runner/wire-host.c" "$proto/WKRWire.c" -lm
"$work/wire-host"
"$cc" -std=gnu99 -Wall -Wextra -Werror -Wno-unknown-pragmas -pthread \
	-I"$src/tests/webkit-runner/fakemach" -I"$proto" -o "$work/channel-host" \
	"$src/tests/webkit-runner/channel-host.c" "$proto/WKRWire.c"
"$work/channel-host"
