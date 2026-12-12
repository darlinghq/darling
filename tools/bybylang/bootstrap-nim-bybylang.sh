#!/bin/bash
# Installs, without root, the two tools this prototype needs:
#
#   Nim       -- downloaded from nim-lang.org into <root>/nim-<version>
#   bybylang  -- cloned from GitHub and compiled with that Nim into <root>/bybylang
#
# Usage: bootstrap-nim-bybylang.sh [install-root]
#   install-root defaults to <this directory>. Re-running is a no-op for what
#   is already there, so it is safe to call from a build step.
set -euo pipefail

NIM_VERSION=${NIM_VERSION:-2.2.4}
BYBYLANG_REPO=${BYBYLANG_REPO:-https://github.com/bobbyshop-vui/bybylang.git}
ROOT=${1:-$(cd "$(dirname "$0")" && pwd)}
mkdir -p "$ROOT"            # the caller names a directory that may not exist yet
ROOT=$(cd "$ROOT" && pwd)

export CCACHE_DISABLE=1   # a ccache wrapper with an unwritable cache breaks the C backend

NIM_DIR=$ROOT/nim-$NIM_VERSION
if [ ! -x "$NIM_DIR/bin/nim" ]; then
	echo "installing Nim $NIM_VERSION into $NIM_DIR"
	mkdir -p "$ROOT"
	curl -fsSL -o "$ROOT/nim.tar.xz" "https://nim-lang.org/download/nim-$NIM_VERSION-linux_x64.tar.xz"
	tar -C "$ROOT" -xf "$ROOT/nim.tar.xz"
	rm -f "$ROOT/nim.tar.xz"
else
	echo "Nim $NIM_VERSION already installed"
fi

BYBY_DIR=$ROOT/bybylang
if [ ! -d "$BYBY_DIR/.git" ]; then
	echo "cloning bybylang into $BYBY_DIR"
	git clone -q --depth 1 "$BYBYLANG_REPO" "$BYBY_DIR"
fi
if [ ! -x "$BYBY_DIR/bybylang" ]; then
	echo "compiling bybylang"
	(cd "$BYBY_DIR" && "$NIM_DIR/bin/nim" c -d:release --hints:off \
		--nimcache:"$BYBY_DIR/.nimcache" -o:bybylang bybylang.nim)
fi

echo "Nim:      $NIM_DIR/bin/nim ($("$NIM_DIR/bin/nim" --version | head -1))"
echo "bybylang: $BYBY_DIR/bybylang"
"$BYBY_DIR/bybylang" --help | head -1
