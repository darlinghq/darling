# SPDX-License-Identifier: GPL-3.0-only
# Sourced by diff.sh, diff_test.sh and ci.sh. wipe_dir DIR removes DIR and what a run left in it, including directories without
# permissions and uchg/uappnd files, which difftree.py --clean makes removable first. It changes no file mode (a hard link shares
# it with names outside). It removes nothing, and returns 1, when the clean refused (a symlink or no directory as DIR, another
# device inside it) or ended with any status but 0 (clean) and 3 (done, entries named on stderr): 1 is what a Python error
# gives and 127 a missing python3. rm -x (macOS only; GNU rm says --one-file-system) keeps rm on one device as a second net, and
# there is no fallback to a plain rm: a rm that does not know it makes wipe_dir fail, and every caller stops on that.
WIPE_HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
wipe_dir() { # DIR
	local d="$1" rc
	[ -e "$d" ] || [ -L "$d" ] || return 0
	python3 -I -B "$WIPE_HERE/difftree.py" --clean "$d"; rc=$? # it names on stderr what it could not make removable
	case "$rc" in 0|3) ;; *) echo "wipe: not removing $d (clean status $rc)" >&2; return 1 ;; esac
	rm -rf -x "${d%"${d##*[!/]}"}"
}
