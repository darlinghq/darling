# SPDX-License-Identifier: GPL-3.0-only
# Sourced by diff.sh, diff_test.sh and ci.sh. wipe_dir DIR removes DIR and what a run left in it, including directories without
# permissions and uchg/uappnd files, which difftree.py --clean makes removable first. It changes no file mode (a hard link shares
# it with names outside). It removes nothing, and returns 1, when the clean refused (a symlink or no directory as DIR, another
# device inside it) or ended with any status but 0 (clean) and 3 (done, entries named on stderr): 1 is what a Python error
# gives and 127 a missing python3. rm -x (macOS only; GNU rm says --one-file-system) keeps rm on one device as a second net, and
# there is no fallback to a plain rm: a rm that does not know it makes wipe_dir fail, and every caller stops on that.
WIPE_HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# wipe_guard DIR MARKER: 0 when wiping DIR is fine for a caller that wipes what it made: DIR is absent, holds the marker file,
# or can be listed and is empty. A DIR that cannot be listed (mode 300 or 000) is refused: its content is not known.
wipe_guard() {
	local d="$1" m="$2" l
	[ -e "$d" ] || return 0
	[ ! -e "$d/$m" ] || return 0
	l="$(ls -A "$d" 2> /dev/null)" || return 1
	[ -z "$l" ]
}
# free_kb DIR: KiB free where DIR is. low_disk DIR: true below MINKB (default 1 GiB), where a full disk would change a result.
free_kb() { df -k "$1" | awk 'NR == 2 { print $4 }'; }
low_disk() { [ "$(free_kb "$1")" -lt "${MINKB:-1048576}" ]; }
wipe_dir() { # DIR
	local d="$1" rc
	[ -e "$d" ] || [ -L "$d" ] || return 0
	python3 -I -B "$WIPE_HERE/difftree.py" --clean "$d"; rc=$? # it names on stderr what it could not make removable
	case "$rc" in 0|3) ;; *) echo "wipe: not removing $d (clean status $rc)" >&2; return 1 ;; esac
	rm -rf -x -- "${d%"${d##*[!/]}"}"
}
