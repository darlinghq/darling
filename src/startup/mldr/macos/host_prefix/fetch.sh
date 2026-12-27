#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# fetch.sh DL_DIR SRC_DIR: downloads the pinned release archives (pins.tsv) into DL_DIR, checks each SHA-256, and extracts
# each into its own new directory SRC_DIR/<name>. Nothing from an archive is run. A download is kept when its hash matches.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
DL="$1"; SRC="$2"
PINS="${PINS:-$HERE/pins.tsv}"
mkdir -p "$DL" "$SRC"
tail -n +2 "$PINS" | while IFS=$'\t' read -r name version sha licence url; do
	file="$DL/${url##*/}"; [ "${file##*/}" != download ] || file="$DL/$name-$version.tar.gz"
	if [ -f "$file" ] && [ "$(shasum -a 256 "$file" | awk '{print $1}')" != "$sha" ]; then rm -f "$file"; fi
	if [ ! -f "$file" ]; then
		curl -sSLf --proto '=https' --max-time 300 -o "$file.part" "$url"
		mv "$file.part" "$file"
	fi
	got="$(shasum -a 256 "$file" | awk '{print $1}')"
	[ "$got" = "$sha" ] || { echo "FAIL: $name: sha256 $got, pinned $sha" >&2; rm -f "$file"; exit 1; }
	[ ! -e "$SRC/$name" ] || continue
	tmp="$(mktemp -d "$SRC/.x.XXXXXX")"
	tar -xf "$file" -C "$tmp" --strip-components=1
	mv "$tmp" "$SRC/$name"
done
