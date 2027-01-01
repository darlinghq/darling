#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# with_limit_test.sh WITH_LIMIT_SH: a test that loops on purpose, with a grandchild, must be ended by the time limit: exit status 124,
# the words on stderr, and the grandchild gone; a command that exits 3 keeps its status.
w=$1
pidfile=$(mktemp)
out=$("$w" 2 sh -c "sleep 100 & echo \$! > $pidfile; while :; do :; done" 2>&1)
rc=$?
[ "$rc" -eq 124 ] || { echo "FAIL: status $rc, not 124"; exit 1; }
case $out in *"ended by the time limit"*) ;; *) echo "FAIL: not named as ended by the time limit: $out"; exit 1 ;; esac
sleep 1
if kill -0 "$(cat "$pidfile")" 2>/dev/null; then echo "FAIL: the grandchild is still there"; kill "$(cat "$pidfile")"; rm -f "$pidfile"; exit 1; fi
rm -f "$pidfile"
"$w" 5 sh -c 'exit 3'
[ $? -eq 3 ] || { echo "FAIL: the status of a command that ends is lost"; exit 1; }
# TERM sent to the script goes to the test, which dies of it: 128 + 15
"$w" 20 sleep 50 &
p=$!
sleep 1
kill -TERM $p
wait $p
[ $? -eq 143 ] || { echo "FAIL: TERM was not passed on (status should be 143)"; exit 1; }
# a test killed by a signal of its own gives 128 + n
"$w" 5 sh -c 'kill -KILL $$'
[ $? -eq 137 ] || { echo "FAIL: a test killed by a signal does not give 128 + n"; exit 1; }
echo PASS with_limit
