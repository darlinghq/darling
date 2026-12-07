#!/bin/sh
# The shellspawn protocol carries each command payload with a 16-bit length. `darling shell` refuses a payload that
# does not fit, with a message and a failure status, instead of sending a truncated length and desynchronizing the
# stream; a payload that fits still works, and the container keeps answering afterwards.
# Run on the host: tests/shellspawn-command-too-long.sh   (DPREFIX selects the prefix)
fail=0
check() { if [ "$1" != 0 ]; then echo "FAIL: $2"; fail=1; fi; }

fits=$(head -c 60000 /dev/zero | tr '\0' a)
out=$(timeout -s KILL 60 darling shell /bin/echo "$fits" 2>&1 </dev/null); rc=$?
check $rc "an argument of 60000 bytes failed (rc $rc)"
[ "$out" = "$fits" ]; check $? "the 60000-byte argument did not come back intact"

big=$(head -c 70000 /dev/zero | tr '\0' a)
out=$(timeout -s KILL 60 darling shell /bin/echo "$big" 2>&1 </dev/null); rc=$?
[ $rc != 0 ] && [ $rc != 137 ]; check $? "an argument of 70000 bytes was not refused (rc $rc)"
case "$out" in *"too large"*) ;; *) check 1 "no 'too large' message for the 70000-byte argument";; esac

out=$(timeout -s KILL 60 darling shell /bin/echo still-up 2>&1 </dev/null); rc=$?
[ "$out" = still-up ]; check $? "the container stopped answering after the refused command ($out)"

[ $fail = 0 ] && echo PASS
exit $fail
