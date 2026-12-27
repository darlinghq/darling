#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Runs mldr_m68k_conform (m68k_conform.c) on the 68000 instruction tests of SingleStepTests/m68000 (MIT, about 138 MB), fetched
# at a fixed commit and checked against m68k_conform.sha256.
#
# Usage: m68k_conform.sh RUNNER [NAME...]    NAME: a file without .json.bin, such as ADD.w (default: all)
# Env: M68K_CONFORM_DIR  keep the files here and use the ones already there (default: a temporary directory, and each file is
#                        deleted as soon as it has run)
#      M68K_CONFORM_JOBS files at a time (default 4)
# Exit 0 only if every file was fetched, matched its checksum and passed.
set -uo pipefail
export LC_ALL=C
COMMIT=64b253116a3de04aaac4346c43680960dc9b67e5
URL="https://raw.githubusercontent.com/SingleStepTests/m68000/$COMMIT/v1"
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SUMS="$HERE/m68k_conform.sha256"

sha256() { if command -v sha256sum >/dev/null; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -d' ' -f1; }

# one NAME: its report goes to $OUT/NAME.txt, and $OUT/NAME.ok exists if it passed
if [ "${1:-}" = --one ]; then
	name="$2"
	want="$(awk -v f="$name.json.bin" '$2 == f { print $1 }' "$SUMS")"
	file="$FILES/$name.json.bin"
	part="$file.$$.part"
	{
		if [ -z "$want" ]; then
			echo "FAIL $name: not in m68k_conform.sha256"
		elif [ ! -f "$file" ] && ! curl -sSfL --retry 3 -o "$part" "$URL/$name.json.bin"; then
			echo "FAIL $name: not fetched"
		elif [ ! -f "$file" ] && [ "$(sha256 "$part")" != "$want" ]; then
			echo "FAIL $name: the checksum of the fetched file is another one"
		elif [ ! -f "$file" ] && ! mv "$part" "$file"; then
			echo "FAIL $name: not kept"
		elif [ "$(sha256 "$file")" != "$want" ]; then
			echo "FAIL $name: the checksum of $file is another one"
		else
			"$RUNNER" "$file" && : >"$OUT/$name.ok"
		fi
	} >"$OUT/$name.txt" 2>&1
	rm -f "$part"
	[ "$KEEP" = 1 ] || rm -f "$file"
	exit 0
fi

[ $# -ge 1 ] && [ -x "$1" ] || { sed -n '6,12s/^# \{0,1\}//p' "$0" >&2; exit 2; }
RUNNER="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
shift
OUT="$(mktemp -d)" || exit 2
trap 'rm -rf "$OUT"' EXIT
KEEP=0
FILES="$OUT"
if [ -n "${M68K_CONFORM_DIR:-}" ]; then
	KEEP=1
	mkdir -p "$M68K_CONFORM_DIR" && FILES="$(cd "$M68K_CONFORM_DIR" && pwd)" || exit 2
fi
export RUNNER OUT KEEP FILES
[ $# -gt 0 ] || set -- $(sed 's/^[0-9a-f]*  //; s/\.json\.bin$//' "$SUMS")
[ $# -gt 0 ] || { echo "FAIL: no names in $SUMS" >&2; exit 2; }
for name in "$@"; do
	awk -v f="$name.json.bin" '$2 == f { found = 1 } END { exit !found }' "$SUMS" || { echo "FAIL $name: not in $SUMS" >&2; exit 2; }
done
printf '%s\n' "$@" | xargs -P "${M68K_CONFORM_JOBS:-4}" -n 1 bash "$HERE/m68k_conform.sh" --one
passed=0
for name in "$@"; do
	grep -v '^PASS: \|^FAIL: [0-9]* files' "$OUT/$name.txt"
	[ -f "$OUT/$name.ok" ] && passed=$((passed + 1))
done
echo "m68k_conform: $passed of $# files passed"
[ "$passed" -eq $# ]
