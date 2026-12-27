# SPDX-License-Identifier: GPL-3.0-only
# Sourced by the suites that run guests under the guest dyld. They do not build it: that fetches sources into whatever EXT
# names, which may be a tree others read.

. "$(dirname "${BASH_SOURCE[0]}")/../../../src/startup/mldr/macos/libsystem/libc/shared_cache.sh"

# need_dyld DIR: go on if DIR/dyld is there, else say how to get one and exit 2. The hint names PREBUILT_DYLD_DIR because
# macOS drops DYLD_* variables, DYLD_OUT among them, on the way into /bin/bash.
need_dyld() {
	NEEDED_DYLD="$1/dyld"
	[ ! -f "$NEEDED_DYLD" ] || return 0
	echo "FAIL: no prebuilt guest dyld at $NEEDED_DYLD" >&2
	echo "Build one with src/startup/mldr/macos/dyld-port/build.sh (OUT and EXT are optional)," >&2
	echo "or set PREBUILT_DYLD_DIR to the directory of an existing build." >&2
	exit 2
}
# copy_dyld DST: a writable copy of the dyld need_dyld found, for the suite to sign
copy_dyld() { copy_file "$NEEDED_DYLD" "$1"; }
