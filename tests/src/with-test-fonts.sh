#!/bin/sh
# Copyright (C) 2026 Lubos Dolezel
#
# Runs the command given as arguments with a fontconfig configuration that lists only the fonts of the tests: those of
# fixture-fonts (generate-fixture-fonts.py) and DejaVu Sans of cocotron's tests/fixtures/fonts. Darling adds the
# fonts it ships. The result is then the same whatever fonts the host has. fontconfig runs on the host side of the
# process, so FONTCONFIG_FILE and the directories are host paths.
dir=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/test-fonts.XXXXXX) || exit 1
trap 'rm -rf "$work"' EXIT
cat > "$work/fonts.conf" <<CONF
<?xml version="1.0"?>
<!DOCTYPE fontconfig SYSTEM "urn:fontconfig:fonts.dtd">
<fontconfig>
	<dir>$dir/fixture-fonts</dir>
	<dir>$dir/../../src/external/cocotron/tests/fixtures/fonts</dir>
	<cachedir>$work/cache</cachedir>
</fontconfig>
CONF
export FONTCONFIG_FILE="$work/fonts.conf"
"$@"
