#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# On a fork, .gitmodules' relative URLs (../darling-X.git) resolve against the fork's owner, and most of those repos exist only
# under the upstream owner. For every relative submodule URL whose repo is missing under the fork's owner, add a global git
# url.<upstream>.insteadOf rule, so the submodule is cloned from upstream. Repos the fork does have are left alone.
# Env: GITHUB_REPOSITORY (owner/repo of this run), UPSTREAM_OWNER (default darlinghq), JOBS (default 16).
set -euo pipefail
owner="${GITHUB_REPOSITORY%%/*}"
upstream="${UPSTREAM_OWNER:-darlinghq}"
[ "$owner" != "$upstream" ] || { echo "running in $upstream: nothing to rewrite"; exit 0; }
cd "$(git rev-parse --show-toplevel)"
export GIT_TERMINAL_PROMPT=0 owner upstream
git config -f .gitmodules --get-regexp '\.url$' | awk '$2 ~ /^\.\.\// {print $2}' | sort -u > "$RUNNER_TEMP/rel-urls.txt"
probe() { # a repo missing under the fork owner prints its rewrite rule; a repo present prints nothing
	local rel="$1" repo
	repo="${rel#../}"
	if git ls-remote --exit-code "https://github.com/$owner/$repo" HEAD > /dev/null 2>&1; then return 0; fi
	if git ls-remote --exit-code "https://github.com/$upstream/$repo" HEAD > /dev/null 2>&1; then
		echo "$repo"
	else
		echo "::warning::$repo exists under neither $owner nor $upstream" >&2
	fi
}
export -f probe
xargs -P "${JOBS:-16}" -I{} bash -c 'probe "$1"' _ {} < "$RUNNER_TEMP/rel-urls.txt" | sort > "$RUNNER_TEMP/rewrite-repos.txt"
n=0
while read -r repo; do
	git config --global --add "url.https://github.com/$upstream/$repo.insteadOf" "https://github.com/$owner/$repo"
	n=$((n + 1))
done < "$RUNNER_TEMP/rewrite-repos.txt"
echo "rewrote $n of $(wc -l < "$RUNNER_TEMP/rel-urls.txt") relative submodule URLs from $owner to $upstream"
