#!/bin/sh
# Usage: sh tests/install-bindir.sh SOURCE_DIR
# Installs the desktop integration of a build whose CMAKE_INSTALL_BINDIR is not "bin"
# into a temporary directory and checks what the installed darling-desktop looks for.
set -eu

src=$(CDPATH= cd "$1" && pwd)
work=$(mktemp -d "${TMPDIR:-/tmp}/darling-bindir.XXXXXX")
work=$(CDPATH= cd "$work" && pwd -P)
trap 'rm -rf -- "$work"' 0
trap 'exit 2' HUP INT TERM

cat > "$work/CMakeLists.txt" <<END
cmake_minimum_required(VERSION 3.13)
project(install_bindir NONE)
include(GNUInstallDirs)
add_subdirectory("$src/src/desktop-integration" desktop)
END
# two levels deep, so that the way back to the prefix differs from the default's too
cmake -S "$work" -B "$work/build" -DCMAKE_INSTALL_PREFIX="$work/prefix" -DCMAKE_INSTALL_BINDIR=program/host/ > "$work/log" 2>&1 &&
	cmake --install "$work/build" >> "$work/log" 2>&1 || { cat "$work/log"; exit 1; }
: > "$work/prefix/program/host/darling"

PYTHONDONTWRITEBYTECODE=1 python3 - "$work/prefix" <<'END'
import importlib.machinery
import importlib.util
import sys
from pathlib import Path

prefix = Path(sys.argv[1])
loader = importlib.machinery.SourceFileLoader("installed", str(prefix / "program/host/darling-desktop"))
installed = importlib.util.module_from_spec(importlib.util.spec_from_loader("installed", loader))
loader.exec_module(installed)
found = installed.default_installation()
launcher = installed.guest_command(prefix)[0]
if found != prefix or launcher != str(prefix / "program/host/darling"):
    sys.exit(f"FAIL: installation {found}, launcher {launcher}")
print("OK")
END
