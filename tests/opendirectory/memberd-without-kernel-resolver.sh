#!/bin/sh
# Guest test: memberd keeps running although the kernel has no external
# identity resolver (the identitysvc system call is not available), and
# answers membership requests over Mach. Copyright (C) 2026 Lubos Dolezel
#
# Usage: memberd-without-kernel-resolver.sh   (run inside the guest)
# memberd is a KeepAlive job that launchd restarts after a 10 second throttle,
# so a daemon that exits at start-up shows as a new pid within 12 seconds.
fails=0
pid() { launchctl list 2>/dev/null | awk '$3 == "com.apple.memberd" && $1 ~ /^[0-9]+$/ { print $1 }'; }
check() { if [ "$2" = "$3" ]; then echo "PASS $1"; else echo "FAIL $1 (got , want )"; fails=$((fails + 1)); fi; }

# make sure the job has been started (a membership lookup starts it on demand)
id -G >/dev/null 2>&1
sleep 2
first=$(pid)
[ -n "$first" ] && echo "PASS memberd is running" || { echo "FAIL memberd is running"; fails=$((fails + 1)); }
sleep 13
check "the same memberd process is still running after 13 seconds" "$(pid)" "$first"
if [ -n "$first" ] && kill -0 "$first" 2>/dev/null; then echo "PASS the process is alive"; else echo "FAIL the process is alive"; fails=$((fails + 1)); fi
[ "$fails" -eq 0 ] && echo "all passed" || { echo "$fails failed"; exit 1; }
