#!/bin/sh
# Usage: extract-fallback.sh <darling.c> <output>
# Writes chooseFsMode() of the launcher, verbatim, for tests/launcher/fallback.c.
awk '/^int chooseFsMode\(void\)$/ { on = 1 } on { print } on && /^}/ { exit }' "$1" > "$2"
grep -q '^}' "$2" || { echo "extract-fallback: chooseFsMode() not found in $1" >&2; exit 1; }
