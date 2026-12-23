#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The CoreServices umbrella must not import Foundation: Foundation's headers import CoreServices, and as modules that
# cycle declares LSRecord twice. Host test (syntax only): needs the host clang and the SDK of the build tree.
# Usage: launchservices-umbrella.sh SDK_DIR     (CC selects the compiler, default: clang)
set -u
sdk=${1:?usage: launchservices-umbrella.sh SDK_DIR}
cc=${CC:-clang}
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT

printf '#import <CoreServices/CoreServices.h>\n' >"$dir/t.m"
# shellcheck disable=SC2086
if ! $cc -target x86_64-apple-darwin20 -isysroot "$sdk" -Wno-nullability-completeness -fsyntax-only -H "$dir/t.m" \
	2>"$dir/err"; then
	echo "FAIL CoreServices.h does not compile"
	grep -m3 error: "$dir/err"
	exit 1
fi
if grep -q '/Foundation\.h$' "$dir/err"; then
	echo "FAIL CoreServices.h imports Foundation"
	exit 1
fi
echo "PASS CoreServices.h does not import Foundation"
