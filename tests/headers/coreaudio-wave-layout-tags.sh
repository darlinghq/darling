#!/bin/sh
#
# This file is part of Darling.
#
# Copyright (C) 2026 Lubos Dolezel
#
# Darling is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# Darling is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with Darling.  If not, see <http://www.gnu.org/licenses/>.

# Checks that the WAVE channel layout tags are visible through the CoreAudio and AudioToolbox umbrella headers
# with the values of the macOS SDK. Host test: needs only the host clang and the SDK of the build tree.
# Usage: coreaudio-wave-layout-tags.sh SDK_DIR     (CC selects the compiler, default: clang)
set -u
sdk=${1:?usage: coreaudio-wave-layout-tags.sh SDK_DIR}
exec ${CC:-clang} -fsyntax-only -target x86_64-apple-macos10.15 -isysroot "$sdk" \
	-iframework "$sdk/System/Library/Frameworks/CoreServices.framework/Frameworks" \
	"$(dirname "$0")/coreaudio-wave-layout-tags.c"
