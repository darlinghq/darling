#!/bin/sh
# Guest test: grep, egrep and fgrep are installed in /usr/bin, where macOS has
# them and where package scripts call them. Copyright (C) 2026 Lubos Dolezel
# Usage: grep-install-location.sh   (runs in the guest, and on macOS)
fails=0
check() { if "$@" >/dev/null 2>&1; then echo "PASS $*"; else echo "FAIL $*"; fails=$((fails + 1)); fi; }

for p in grep egrep fgrep; do
	check test -x /usr/bin/$p
done
check test "$(printf "abc\nxyz\n" | /usr/bin/grep -c b)" = 1
check test "$(printf "abc\nxyz\n" | /usr/bin/egrep -c "x|b")" = 2
check test "$(printf "a.c\nabc\n" | /usr/bin/fgrep -c a.c)" = 1
[ "$fails" -eq 0 ] && echo "all passed" || { echo "$fails failed"; exit 1; }
