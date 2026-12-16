#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds the tests of tests/src that are about the legacy ABI and the frameworks of Mac OS X 10.5 and earlier (the
# programs listed below) for the i386 slice (the legacy Objective-C ABI), as i386_<name> in the output
# directory. Each program links the Cocoa umbrella only, as a program built for Mac OS X does: the symbols of
# Foundation are bound through Cocoa's re-exports.
#
#   build-i386.sh <build directory> <output directory> [<installed Darling root>]
#
# Needs the host clang. Run them in the guest: `darling shell /Volumes/SystemRoot/<output>/i386_<name>` exits with 0
# and prints "PASS, 0 failures".
set -e
B=$(realpath "$1")
OUT=$(realpath -m "$2")
ROOT=$(realpath "${3:-/usr/local/libexec/darling}")
HERE=$(dirname "$(realpath "$0")")
S=$(realpath "$HERE/../..")
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
mkdir -p "$OUT"
ln -sf "$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld" "$W/ld"
SDK=$S/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk
for name in foundation_constant_string_fragile foundation_handler2_fragile foundation_legacy_locale_keys libsystem_kernel_legacy_select foundation_enumerator_mutation quicktime_enter_movies preferencepanes_legacy_abi imageio_source_nil_data; do
	src=$S/tests/src/$name.m
	[ -f "$src" ] || src=$S/tests/src/$name.c
	# the framework a test is about, besides Cocoa
	case $name in
	quicktime_*) framework="-framework QuickTime" ;;
	preferencepanes_*) framework="-framework PreferencePanes" ;;
	imageio_*) framework="-framework ImageIO" ;;
	*) framework="" ;;
	esac
	clang -target i386-apple-macos10.13 -isysroot "$SDK" -Wno-incompatible-sysroot -Wno-deprecated-declarations \
		-fno-objc-arc -c -o "$W/$name.o" "$src"
	clang -target i386-apple-macos10.13 -isysroot "$SDK" -Wno-incompatible-sysroot -B "$W" -Wl,-syslibroot,"$ROOT" \
		-F"$ROOT/System/Library/Frameworks" -o "$OUT/i386_$name" "$W/$name.o" -framework Cocoa $framework
done
