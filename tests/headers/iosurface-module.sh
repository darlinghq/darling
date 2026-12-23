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

# Compile probes for IOSurface as a module: it can be imported, the module declares both the C
# API and the Objective-C class, and plain C can still include it. Host test: needs only the host clang
# and the SDK of the build tree.
# Usage: iosurface-module.sh SDK_DIR     (CC selects the compiler, default: clang)
# Foundation imports <AE/AE.h>, which the SDK ships as a subframework of CoreServices.
# SWIFTC, with SWIFTFLAGS for the target and the standard library, also runs the Swift check.
set -u
sdk=${1:?usage: iosurface-module.sh SDK_DIR}
cc=${CC:-clang}
fail=0
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
subframeworks="$sdk/System/Library/Frameworks/CoreServices.framework/Frameworks"

probe() { # name language source
	printf '%s\n' "$3" > "$dir/probe"
	if $cc -fsyntax-only -Wno-everything -Werror=implicit-function-declaration -fmodules \
		-fmodules-cache-path="$dir/cache" -target x86_64-apple-macos10.13 -isysroot "$sdk" -iframework "$subframeworks" \
		-x "$2" "$dir/probe" 2>"$dir/err"; then echo "PASS $1"; else echo "FAIL $1"; head -3 "$dir/err"; fail=1; fi
}

probe "@import IOSurface" objective-c '@import IOSurface;
size_t c(IOSurfaceRef r) { return IOSurfaceGetWidth(r); }
NSInteger o(IOSurface *s) { IOSurfacePropertyKey k = IOSurfacePropertyKeyWidth; return s.width + k.length; }'
probe "@import with CoreGraphics" objective-c '@import CoreGraphics;
@import IOSurface;
size_t c(IOSurfaceRef r) { return IOSurfaceGetWidth(r); }'
probe "C include" c '#include <IOSurface/IOSurface.h>
size_t c(IOSurfaceRef r) { return IOSurfaceGetWidth(r); }'
# Swift must tell the C type and the class apart and know the keys as members of their type.
if [ -n "${SWIFTC:-}" ]; then
	cat > "$dir/probe.swift" <<'EOF'
import IOSurface
func c(_ r: IOSurfaceRef) -> Int { return IOSurfaceGetWidth(r) }
func o(_ s: IOSurface) -> Int { return s.width }
let key: IOSurfacePropertyKey = .width
EOF
	if "$SWIFTC" -typecheck -sdk "$sdk" -module-cache-path "$dir/swift" \
		-Xcc -iframework -Xcc "$subframeworks" ${SWIFTFLAGS:-} \
		"$dir/probe.swift" 2>"$dir/err"; then echo "PASS Swift import"
	else echo "FAIL Swift import"; grep -m3 error: "$dir/err"; fail=1; fi
else echo "SKIP Swift import: SWIFTC is not set"; fi
exit $fail
