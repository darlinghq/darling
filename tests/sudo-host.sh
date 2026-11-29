#!/bin/sh
#
# This file is part of Darling.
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

# Usage: sh tests/sudo-host.sh SOURCE_DIR parser|cli [HOST_CC]
# CTest registers these as sudo_parser and sudo_cli:
#   (cd build && ctest --output-on-failure -R '^sudo_(parser|cli)$')
# CC_FOR_BUILD selects a host compiler executable, overriding HOST_CC and cc.
# CFLAGS_FOR_BUILD adds host flags, e.g. -fsanitize=address,undefined for parser.
# Target CC/CFLAGS are deliberately not used; these binaries run on the host.
set -efu

if [ "$#" -lt 2 ] || [ "$#" -gt 3 ]; then
	echo "Usage: $0 SOURCE_DIR parser|cli [HOST_CC]" >&2
	exit 2
fi
src=$(CDPATH= cd "$1" && pwd)
suite=$2
cc=${CC_FOR_BUILD:-${3:-cc}}
case "$suite" in
	parser) source_file=sudo_parser.c ;;
	cli) source_file=sudo_cli_host.c ;;
	*) echo "Unknown sudo test suite: $suite" >&2; exit 2 ;;
esac

work=$(mktemp -d "${TMPDIR:-/tmp}/darling-sudo-host.XXXXXX")
trap 'rm -rf "$work"' 0
trap 'exit 2' HUP INT TERM
work=$(CDPATH= cd "$work" && pwd)

# Split CFLAGS_FOR_BUILD into flags; pathname expansion is disabled above.
"$cc" -std=c99 -Wall -Wextra -Werror ${CFLAGS_FOR_BUILD:-} \
	"$src/tests/src/$source_file" -o "$work/sudo-$suite"
case "$suite" in
	parser) "$work/sudo-parser" ;;
	cli) sh "$src/tests/sudo-cli.sh" "$work/sudo-cli" ;;
esac
