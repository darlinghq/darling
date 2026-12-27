# SPDX-License-Identifier: GPL-3.0-only
# Sourced. A tree is shared when a file .shared-cache is in it or in a parent of its physical path: fetch scripts only verify
# such a tree and build scripts never write into one. It lives beside musl's fetch.sh so that scratch copies of libsystem/
# carry it. SHARED_CACHE_REFRESH is set by refresh_cache.sh alone, to the one marked directory it is updating.

# physical_path PATH: PATH made absolute with every symlink resolved, as pwd -P gives it; components need not exist
physical_path() {
	local rest="$1" cur="" comp link hops=0
	case "$rest" in /*) ;; *) cur="$(pwd -P)"; cur="${cur%/}" ;; esac
	while [ -n "$rest" ]; do
		comp="${rest%%/*}"
		case "$rest" in */*) rest="${rest#*/}" ;; *) rest="" ;; esac
		case "$comp" in
		'' | .) continue ;;
		..) cur="${cur%/*}"; continue ;;
		esac
		if [ -L "$cur/$comp" ]; then
			hops=$((hops + 1)); [ "$hops" -le 40 ] || return 1
			link="$(readlink "$cur/$comp")" || return 1
			case "$link" in /*) cur="" ;; esac
			rest="$link${rest:+/$rest}"
		else
			cur="$cur/$comp"
		fi
	done
	printf '%s\n' "${cur:-/}"
}

# Every copy a script takes of a tree or a file from EXT, CXX_EXT, MUSL or a prebuilt dyld goes through these two
# (tests/mldr/macos/shared_cache.sh checks that): the source may be read-only, and cp keeps its modes.
# copy_tree SRC DST: what is in SRC, to DST, writable; "/." copies the files even where SRC is a symlink, never the link.
# A DST that an earlier copy left read-only is opened first, never one in a shared tree.
copy_tree() { refuse_shared "$2"; { [ ! -d "$2" ] || chmod -R u+w "$2"; } && cp -R "$1/." "$2" && chmod -R u+w "$2"; }
# copy_file SRC DST: replaces DST, which an earlier copy may have left read-only
copy_file() { rm -f "$2" && cp "$1" "$2" && chmod u+w "$2"; }

# shared_root PATH: prints the marked directory that makes PATH shared; status 1 if there is none
shared_root() {
	local p
	p="$(physical_path "$1")" || { printf '%s\n' "$1"; return 0; } # a symlink loop: assume the worst
	while :; do
		if [ -e "${p%/}/.shared-cache" ] && [ "$p" != "${SHARED_CACHE_REFRESH:-}" ]; then
			printf '%s\n' "$p"; return 0
		fi
		[ "$p" != / ] || return 1
		p="${p%/*}"; p="${p:-/}"
	done
}

shared_fail() { # DIR WHY
	echo "FAIL: $1 $2. It is in the shared cache $(shared_root "$1"), nothing was changed. ${SHARED_HINT:-Use a tree of your own, or have whoever owns the cache run src/startup/mldr/macos/refresh_cache.sh on it.}" >&2
}

# shared_verify DIR SHA [sparse patterns...]: DIR is a checkout of SHA holding the files those patterns name (without
# patterns, all files). Only reads: --no-optional-locks keeps git from refreshing the index, GIT_NO_LAZY_FETCH from
# fetching an object a partial clone does not have.
shared_verify() {
	local d="$1" sha="$2" have list f; shift 2
	local -x GIT_NO_LAZY_FETCH=1
	[ -e "$d/.git" ] || { shared_fail "$d" "is missing"; return 1; }
	have="$(git --no-optional-locks -C "$d" rev-parse HEAD 2> /dev/null)" || have="an unreadable commit"
	[ "$have" = "$sha" ] || { shared_fail "$d" "is at $have, not at $sha"; return 1; }
	git --no-optional-locks -C "$d" diff-index --cached --quiet HEAD -- || { shared_fail "$d" "has an index that differs from $sha"; return 1; }
	if [ "$#" -gt 0 ]; then
		# as arguments: git reads a pattern file only up to the size it has at first, which for a pipe may be nothing yet
		list="$(git --no-optional-locks -C "$d" -c core.quotePath=false ls-files -c -i "${@/#/--exclude=}")"
	else
		list="$(git --no-optional-locks -C "$d" -c core.quotePath=false ls-files -c)"
	fi || { shared_fail "$d" "cannot be listed"; return 1; }
	[ -n "$list" ] || { shared_fail "$d" "holds none of the files it should"; return 1; }
	while IFS= read -r f; do
		[ -z "$f" ] || [ -e "$d/$f" ] || [ -L "$d/$f" ] || { shared_fail "$d" "does not hold $f"; return 1; }
	done <<< "$list"
}

# refuse_shared DIR...: a build must not write into a shared tree
refuse_shared() {
	local d root
	for d in "$@"; do
		root="$(shared_root "$d")" || continue
		echo "FAIL: $d is in the shared cache $root; nothing was changed. Use an output directory of your own." >&2
		exit 1
	done
}
