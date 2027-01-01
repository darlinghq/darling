# SPDX-License-Identifier: GPL-3.0-only
# Sourced by diff.sh, diff_test.sh and ci.sh. wipe_dir DIR removes DIR and what a run left in it, including directories without
# permissions and uchg/uappnd files, which difftree.py --clean makes removable first. It changes no file mode (a hard link shares
# it with names outside) and refuses, without removing anything, a DIR that is a symlink or no directory (status 1).
WIPE_HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
wipe_dir() { # DIR
	local d="$1" rc
	[ -e "$d" ] || [ -L "$d" ] || return 0
	python3 -I -B "$WIPE_HERE/difftree.py" --clean "$d"; rc=$? # it names on stderr what it could not make removable
	[ "$rc" != 2 ] || { echo "wipe: not removing $d" >&2; return 1; }
	rm -rf "${d%"${d##*[!/]}"}"
}
