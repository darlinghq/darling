#!/usr/bin/env bash
# usage: nightly-publish.sh <directory of darling-<distro>-<cpu>.tar>, with GITHUB_REPOSITORY,
# GITHUB_SHA, GITHUB_RUN_ID and DATE set. Replaces the "nightly" pre-release with one holding only these files.
# The new release is uploaded as a draft first, so the public one is never empty or half replaced.
set -euo pipefail
repo=$GITHUB_REPOSITORY sha=$GITHUB_SHA
distros=$("$(dirname "$(realpath "$0")")/nightly-image.sh" --list)

release_ids() { # <tag regex> <draft: true|false>
	gh api --paginate "repos/$repo/releases?per_page=100" \
		--jq ".[] | select((.tag_name | test(\"^($1)\$\")) and .draft == $2) | .id"
}
show() { # <release id>
	gh api -X PATCH "repos/$repo/releases/$1" -f tag_name=nightly -F draft=false -f make_latest=false > /dev/null
}
# first repair what a stopped run left behind, whether or not there is anything to publish
old=$(release_ids nightly false)
if [[ ! $old ]]; then
	old=$(release_ids nightly-old true)
	[[ -z $old ]] || show "$old"
fi
# the list can lag behind and still show the restored one as a draft
for id in $(release_ids 'nightly-(staging|old)' true); do [[ $id = "$old" ]] || gh api -X DELETE "repos/$repo/releases/$id"; done

# no bundle at all means no directory either
mkdir -p "$1"
cd "$1"

assets=() missing=()
for distro in $distros; do
	for cpu in x86_64 arm64; do
		file=darling-$distro-$cpu.tar
		if [[ -f $file ]]; then
			assets+=("$file")
		else
			missing+=("$distro $cpu")
		fi
	done
done
((${#assets[@]})) || { echo 'no packages passed; the release stays as it is' >&2; exit 1; }
complete=true
((${#missing[@]} == 0)) || complete=false

if [[ $old ]]; then
	run=$(gh api "repos/$repo/releases/$old" --jq .body | sed -n 's/.*<!-- nightly sha=.* run=\([0-9]*\) .*/\1/p')
	if [[ $run && $run -gt $GITHUB_RUN_ID ]]; then
		echo "the nightly is from the later run $run; not replacing it"
		exit 0
	fi
fi

sha256sum "${assets[@]}" > SHA256SUMS
url=https://github.com/$repo/releases/download/nightly
{
	cat <<NOTES
Unsigned test builds of commit $sha, $DATE. Each file holds the packages of one distribution and CPU,
which were installed and started in a clean container. On ARM, take the arm64 file. Checksums: SHA256SUMS.
The arm64 packages don't run Intel programs yet. On Arch and Omarchy pacman asks for a Vulkan driver;
vulkan-swrast needs no GPU. In an empty directory:

NOTES
	for distro in $distros; do
		cpu=x86_64
		[[ -f darling-$distro-$cpu.tar ]] || cpu=arm64
		[[ -f darling-$distro-$cpu.tar ]] || continue
		case $distro in
		ubuntu-* | debian-*) command='sudo apt install ./*.deb' ;;
		fedora-*) command='sudo dnf upgrade && sudo dnf install ./*.rpm' ;;
		arch) command='sudo pacman -U ./*.pkg.tar.zst' ;;
		*) echo "no install command for $distro" >&2; exit 1 ;;
		esac
		printf '%s\n```\ncurl -fL %s/darling-%s-%s.tar | tar -x\n%s\n```\n' "$distro" "$url" "$distro" "$cpu" "$command"
	done
	((${#missing[@]} == 0)) || { echo 'Missing tonight, because the build or the check failed:'; printf -- '- %s\n' "${missing[@]}"; }
	echo "<!-- nightly sha=$sha date=$DATE run=$GITHUB_RUN_ID complete=$complete -->"
} > notes.md

gh release create nightly-staging -R "$repo" --draft --prerelease --latest=false \
	--title "Nightly $DATE" --notes-file notes.md "${assets[@]}" SHA256SUMS
# a new draft can be missing from the list for a moment
for _ in {1..12}; do
	new=$(release_ids nightly-staging true)
	[[ -z $new ]] || break
	sleep 5
done
[[ $new =~ ^[0-9]+$ ]] || { echo "expected one staging draft, found: $new" >&2; exit 1; }

# two published releases cannot share a tag, so the old one is hidden right before the new one shows
[[ -z $old ]] || gh api -X PATCH "repos/$repo/releases/$old" -f tag_name=nightly-old -F draft=true > /dev/null
show "$new" || { [[ -z $old ]] || show "$old"; exit 1; }
[[ -z $old ]] || gh api -X DELETE "repos/$repo/releases/$old"
# Showing the release created the tag if there was none, but not necessarily at this commit. GitHub refuses the
# move if a workflow file has changed on the default branch since; the packages are right all the same.
gh api -X PATCH "repos/$repo/git/refs/tags/nightly" -f sha="$sha" -F force=true > /dev/null ||
	echo "::warning::the release is published, but its tag could not be moved to $sha"
