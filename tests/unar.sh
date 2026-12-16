#!/bin/bash
# Behaviour test for the bundled unar and lsar. Copyright (C) 2026 Lubos Dolezel
#
# Usage: unar.sh [fixtures-dir]       (default: unar-fixtures next to this script)
# Unpacks BinHex archives of classic Mac files (made by unar-fixtures/make-hqx.py) and checks that the
# files are stored the Mac way: the data file exists even when its fork is empty, the resource fork is
# the com.apple.ResourceFork extended attribute and the Finder info holds the file type and creator.
# No AppleDouble "._" files may be left behind. Prints PASS/FAIL lines and exits non-zero on failure.

FIX=${1:-$(cd "$(dirname "$0")" && pwd)/unar-fixtures}
T=$(mktemp -d /tmp/unartest.XXXXXX) || exit 2
trap 'cd /; rm -rf "$T"' EXIT
cd "$T" || exit 2
fails=0

pass() { echo "PASS $1"; }
fail() { echo "FAIL $1"; fails=$((fails + 1)); }
eq() { if [ "$2" = "$3" ]; then pass "$1"; else fail "$1 (got '$2', want '$3')"; fi; }
# the first 8 bytes of the Finder info (type and creator), as text
typecreator() { xattr -px com.apple.FinderInfo "$1" 2>/dev/null | tr -d ' \n' | cut -c1-16 | xxd -r -p; }
rsrcsize() { xattr -px com.apple.ResourceFork "$1" 2>/dev/null | tr -d ' \n' | wc -c | awk '{print $1 / 2}'; }

# --- lsar lists an archive
lsar "$FIX/both.hqx" > list.txt 2>&1
eq "lsar succeeds" "$?" 0
if grep -qx 'Both Forks' list.txt; then pass "lsar lists the archive entry"; else fail "lsar lists the archive entry"; fi
if head -1 list.txt | grep -q 'BinHex'; then pass "lsar names the archive format"; else fail "lsar names the archive format"; fi

# --- both forks
mkdir both
unar -q -o both "$FIX/both.hqx" >/dev/null 2>&1
eq "unar succeeds on a BinHex archive with both forks" "$?" 0
eq "data fork is the data file" "$(cat 'both/Both Forks' 2>/dev/null | tr '\r' '\n')" "Hello from the data fork"
eq "resource fork is the com.apple.ResourceFork attribute" "$(rsrcsize 'both/Both Forks')" 300
eq "Finder info has the type and creator" "$(typecreator 'both/Both Forks')" "TEXTttxt"
eq "no AppleDouble file is left" "$(ls -A both | tr '\n' '/')" "Both Forks/"

# --- empty data fork: the data file is created nevertheless
mkdir rsrc
unar -q -o rsrc "$FIX/rsrc-only.hqx" >/dev/null 2>&1
eq "unar succeeds on an archive with an empty data fork" "$?" 0
if [ -f 'rsrc/Rsrc Only' ]; then pass "data file exists although its fork is empty"; else fail "data file exists although its fork is empty"; fi
eq "the empty data file has size 0" "$(wc -c < 'rsrc/Rsrc Only' 2>/dev/null | tr -d ' ')" 0
eq "resource fork of the empty-data file" "$(rsrcsize 'rsrc/Rsrc Only')" 300
eq "Finder info type and creator of the empty-data file" "$(typecreator 'rsrc/Rsrc Only')" "APPLTEST"

# --- errors
unar -q -o rsrc "$T/no-such-archive" >/dev/null 2>&1
if [ $? -ne 0 ]; then pass "unar fails on a missing archive"; else fail "unar fails on a missing archive"; fi

[ $fails -eq 0 ]
