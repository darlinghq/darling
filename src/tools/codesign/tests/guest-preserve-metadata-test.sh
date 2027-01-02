#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel

# Run in a Darling guest with a Mach-O executable and an empty scratch directory.
set -euo pipefail

binary=${1:?usage: $0 <Mach-O executable> <empty scratch directory>}
work=${2:?usage: $0 <Mach-O executable> <empty scratch directory>}
codesign=${CODESIGN:-codesign}
mkdir -p "$work"
test -z "$(ls -A "$work")"

for value in old new; do
	cat > "$work/$value.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>org.darling.codesign.tests</key><string>$value</string></dict></plist>
PLIST
done

inspect() {
	local path=$1 flags=$2 identifier=$3 entitlement=$4
	"$codesign" --verify --strict "$path"
	"$codesign" --display --verbose=2 "$path" 2> "$work/display.log"
	"$codesign" --display --entitlements :- "$path" > "$work/output.plist"
	grep -Eq "^CodeDirectory .*flags=$flags\(" "$work/display.log"
	case "$identifier" in
		none)
			if grep -Fxq 'Identifier=org.darling.codesign.tests.old' "$work/display.log"; then
				echo 'identifier was unexpectedly preserved' >&2
				return 1
			fi
			;;
		*) grep -Fxq "Identifier=org.darling.codesign.tests.$identifier" "$work/display.log" ;;
	esac
	if test "$entitlement" != none; then
		grep -Fq "<string>$entitlement</string>" "$work/output.plist"
	else
		test ! -s "$work/output.plist"
	fi
}

original="$work/original"
cp "$binary" "$original"
"$codesign" -f -s - -i org.darling.codesign.tests.old --entitlements "$work/old.plist" \
	-o runtime,hard "$original"
inspect "$original" 0x10102 old old

preserved="$work/preserved"
cp "$original" "$preserved"
"$codesign" -f -s - --preserve-metadata=identifier,entitlements,flags "$preserved"
inspect "$preserved" 0x10102 old old

bare="$work/bare"
cp "$original" "$bare"
"$codesign" -f -s - --preserve-metadata --generate-entitlement-der "$bare"
inspect "$bare" 0x10102 old old

overrides="$work/overrides"
cp "$original" "$overrides"
"$codesign" -f -s - --preserve-metadata=identifier,entitlements,flags \
	--identifier org.darling.codesign.tests.new --entitlements "$work/new.plist" --options kill "$overrides"
inspect "$overrides" 0x202 new new

zero_flags="$work/zero-flags"
cp "$original" "$zero_flags"
"$codesign" -f -s - --preserve-metadata=identifier,entitlements,flags --options=0 "$zero_flags"
inspect "$zero_flags" 0x10102 old old

selected="$work/selected"
cp "$original" "$selected"
"$codesign" -f -s - --preserve-metadata=identifier "$selected"
inspect "$selected" 0x2 old none

empty_list="$work/empty-list"
cp "$original" "$empty_list"
"$codesign" -f -s - --preserve-metadata= "$empty_list"
inspect "$empty_list" 0x2 old none

repeat="$work/repeat"
cp "$original" "$repeat"
"$codesign" -f -s - --preserve-metadata=identifier --preserve-metadata=entitlements "$repeat"
inspect "$repeat" 0x2 none old

constraints="$work/constraints"
cp "$original" "$constraints"
"$codesign" -f -s - --preserve-metadata=identifier,flags,runtime,launch-constraints,library-constraints "$constraints"
inspect "$constraints" 0x10102 old none

unknown="$work/unknown"
cp "$original" "$unknown"
if "$codesign" -f -s - --preserve-metadata=identifier,no-such-field "$unknown" 2> "$work/unknown.log"; then
	echo 'accepted an unknown preserve-metadata field' >&2
	exit 1
fi
grep -Fq 'the option --preserve-metadata field is not supported' "$work/unknown.log"

if "$codesign" -s - --preserve-metadata=identifier,entitlements,flags "$original"; then
	echo 'overwrote the existing signature without --force' >&2
	exit 1
fi
inspect "$original" 0x10102 old old

echo 'PASS: metadata preservation is selective and explicit signing options override it'
