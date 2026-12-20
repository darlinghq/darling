#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# On a fork, .gitmodules' relative URLs (../darling-X.git) resolve against the fork's owner, and most of those repos exist only
# under the upstream owner, or exist there with an older commit than the one the superproject pins. Every URL under the fork's owner
# is rewritten to the upstream owner, except the relative-URL repos that have their pinned commit (identity rules: longer prefix wins).
# Nested submodules only show after checkout, hence the blanket rule. The main repository is already checked out and not refetched.
# Env: GITHUB_REPOSITORY (owner/repo of this run), UPSTREAM_OWNER (default darlinghq), JOBS (default 16).
set -euo pipefail
owner="${GITHUB_REPOSITORY%%/*}"
upstream="${UPSTREAM_OWNER:-darlinghq}"
[ "$owner" != "$upstream" ] || { echo "running in $upstream: nothing to rewrite"; exit 0; }
cd "$(git rev-parse --show-toplevel)"
export GIT_TERMINAL_PROMPT=0 owner upstream
# "path repo sha" for every submodule with a relative URL; the sha is the commit the superproject pins
git config -f .gitmodules --get-regexp '\.url$' | awk '$2 ~ /^\.\.\// {sub(/^submodule\./, "", $1); sub(/\.url$/, "", $1); print $1, $2}' |
	while read -r path rel; do
		echo "$path ${rel#../} $(git ls-tree HEAD -- "$path" | awk '{print $3}')"
	done > "$RUNNER_TEMP/rel-urls.txt"
has_commit() { # owner repo sha: fetch only that commit object (no trees, no blobs) into a scratch repo
	local d
	d=$(mktemp -d)
	git init -q "$d"
	git -C "$d" fetch -q --depth 1 --filter=tree:0 "https://github.com/$1/${2%.git}.git" "$3" > /dev/null 2>&1
	local rc=$?
	rm -rf "$d"
	return $rc
}
probe() { # prints the repo when the fork owner has the commit the superproject pins
	local path="$1" repo="$2" sha="$3"
	[ -n "$sha" ] || return 0
	if has_commit "$owner" "$repo" "$sha"; then
		echo "$repo"
	elif ! has_commit "$upstream" "$repo" "$sha"; then
		echo "::warning::$path: commit $sha is under neither $owner/$repo nor $upstream/$repo" >&2
	fi
}
export -f probe has_commit
xargs -P "${JOBS:-16}" -L1 bash -c 'probe "$@"' _ < "$RUNNER_TEMP/rel-urls.txt" | sort -u > "$RUNNER_TEMP/keep-repos.txt"
# Nested submodules (inside corecrypto, darling-dmg, ...) have relative URLs that only show after checkout, so everything under the
# fork owner goes to upstream; the longer identity rule below wins for the repos the fork can supply.
git config --global --add "url.https://github.com/$upstream/.insteadOf" "https://github.com/$owner/"
n=0
while read -r repo; do
	git config --global --add "url.https://github.com/$owner/$repo.insteadOf" "https://github.com/$owner/$repo"
	n=$((n + 1))
done < "$RUNNER_TEMP/keep-repos.txt"
echo "everything under $owner goes to $upstream except $n of $(cut -d' ' -f2 "$RUNNER_TEMP/rel-urls.txt" | sort -u | wc -l) relative-URL repos that have their pinned commit"
