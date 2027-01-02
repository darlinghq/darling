#!/bin/bash
# Archive Utility.app: archives opened with LaunchServices (open in the guest) are expanded next to themselves, the
# application quits when it is done and shows an alert for an archive it can't expand. See archive-utility.md.
# Needs DARLING_SKILLS (a darling-skills checkout), DARLING_ROOT (the installed tree), and a display of your own,
# exported before the Darling container starts (it keeps the environment it started with; run `darling shutdown`
# first): X11 with DISPLAY (and xdotool), or Wayland with WAYLAND_DISPLAY, XDG_RUNTIME_DIR, SWAYSOCK and
# DARLING_APPKIT_BACKEND=wayland (and swaymsg, wtype).
# Prints PASS/FAIL lines and exits non-zero if anything failed.
set -u

here=$(cd "$(dirname "$0")" && pwd)
app=ArchiveUtility
. "$here/finder-lib.sh"
# the process name of the application, as ps shows it
running() { guest running "ps ax | grep -c '[A]rchive Utility.app/Contents/MacOS/ArchiveUtility'"; cat "$work/running.out"; }
wait_gone() { # <seconds>: until Archive Utility is not running; 0 if it went
	local i
	for ((i = 0; i < $1; i++)); do [ "$(running)" = 0 ] && return 0; sleep 1; done
	return 1
}

mkdir -p "$work/fx"
python3 -I "$here/archive-utility-fixtures/make-fixtures.py" "$work/fx"
cp "$here/unar-fixtures/both.hqx" "$work/fx/"

# fresh <name> <archive>: a folder of its own holding a copy of the archive
fresh() {
	mkdir -p "$work/$1"
	cp "$work/fx/$2" "$work/$1/"
}

# A single file: expanded next to the archive; the application quits when it is done
fresh solo solo.zip
guest open-solo "open '$gw/solo/solo.zip'"
if [ "$(rc open-solo)" = 0 ] && waitfor 60 "$work/solo/hello.txt" && wait_gone 30; then
	if [ "$(cat "$work/solo/hello.txt")" = Hello ] && [ "$(ls "$work/solo" | tr '\n' /)" = "hello.txt/solo.zip/" ]; then pass "a zip with one file"; else fail "a zip with one file: $(ls -A "$work/solo" | tr '\n' /)"; fi
else
	fail "a zip with one file: rc $(rc open-solo) $(outputs open-solo), running $(running), $(ls -A "$work/solo" | tr '\n' /)"
fi

# The name is taken: " 2"
guest open-solo2 "open '$gw/solo/solo.zip'"
if waitfor 60 "$work/solo/hello 2.txt" && wait_gone 30; then pass "a name that is taken gets \" 2\""; else fail "a name that is taken: $(ls -A "$work/solo" | tr '\n' /)"; fi

# Several items: a folder named after the archive
fresh multi multi.zip
guest open-multi "open '$gw/multi/multi.zip'"
if waitfor 60 "$work/multi/multi/two.txt" && wait_gone 30 && [ "$(ls "$work/multi/multi" | tr '\n' /)" = "one.txt/two.txt/" ]; then pass "a zip with several items"; else fail "a zip with several items: $(ls -AR "$work/multi" | tr '\n' /)"; fi

# A folder, tar.gz and the resource fork of a classic file, in one go: three archives opened together
fresh together folder.zip
fresh together tree.tar.gz
cp "$work/fx/both.hqx" "$work/together/"
guest open-together "open '$gw/together/folder.zip' '$gw/together/tree.tar.gz' '$gw/together/both.hqx'"
if waitfor 90 "$work/together/Docs/sub/deep.txt" "$work/together/Tree/y.txt" "$work/together/Both Forks" && wait_gone 60; then
	guest attrs "echo \$(xattr -px com.apple.FinderInfo '$gw/together/Both Forks' | tr -d ' \n' | cut -c1-16) \$(xattr -px com.apple.ResourceFork '$gw/together/Both Forks' | tr -d ' \n' | wc -c | tr -d ' ')"
	# the first 8 bytes of the Finder info (TEXTttxt), and the resource fork's size in hex digits (300 bytes)
	if [ "$(cat "$work/attrs.out")" = "5445585474747874 600" ]; then pass "three archives at once, with the Finder info and resource fork"; else fail "Finder info and resource fork: $(cat "$work/attrs.out")"; fi
else
	fail "three archives at once: running $(running), $(ls -A "$work/together" | tr '\n' /)"
fi

# An archive that can't be expanded: an alert, nothing left, and the application quits once it is answered
fresh bad garbage.zip
guest open-bad "open '$gw/bad/garbage.zip'"
alert=
for ((i = 0; i < 30; i++)); do
	WID=$(find_windows "" | tail -1)
	[ -n "$WID" ] && alert=$WID && break
	sleep 1
done
if [ -n "$alert" ]; then
	shot alert
	key Return
	if wait_gone 20 && [ "$(ls -A "$work/bad" | tr '\n' /)" = "garbage.zip/" ]; then pass "an archive that can't be expanded: an alert, nothing left"; else fail "bad archive: running $(running), $(ls -A "$work/bad" | tr '\n' /)"; fi
else
	fail "bad archive: no alert window ($(outputs open-bad))"
fi

[ $failures = 0 ]
