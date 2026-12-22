#!/usr/bin/env bash
# usage: nightly-prepare.sh, with GITHUB_REPOSITORY, GITHUB_SHA, GITHUB_OUTPUT and FORCE set.
# Sets the outputs distros, date and build; build is false if the nightly already has everything of this commit.
set -euo pipefail
build=true
if body=$(gh release view nightly -R "$GITHUB_REPOSITORY" --json body --jq .body 2>&1); then
	# a nightly with a distribution missing is built again
	if [[ ${FORCE:-} != true && $body == *"<!-- nightly sha=$GITHUB_SHA "*" complete=true -->"* ]]; then
		build=false
	fi
elif [[ $body != *"release not found"* ]]; then
	echo "cannot read the nightly release: $body" >&2
	exit 1
fi
distros=$("$(dirname "$0")/nightly-image.sh" --list | jq -Rc 'split(" ")')
printf 'distros=%s\nbuild=%s\ndate=%s\n' "$distros" "$build" "$(date -u +%Y%m%d)" | tee -a "$GITHUB_OUTPUT"
