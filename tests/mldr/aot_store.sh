#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
# aot_store.sh <darling-aot> <directory>: what darling-aot does when it cannot write all or some of its files. The
# libraries are made up. The checks that rely on permissions are left out for root, whom they do not stop.
set -u
aot=$1
work=$(mktemp -d "$2/aot-store.XXXXXX") || exit 1
trap 'chmod -R u+w "$work"; rm -rf "$work"' EXIT
failures=0
check() { # check <what> <command...>
	local what=$1
	shift
	"$@" || { echo "FAIL: $what"; failures=$((failures + 1)); }
}
root=$work/root
store=$root/private/var/db/darling-aot
mkdir -p "$root/usr/lib" "$root/private/var/db"

# Libraries of functions of 16 bytes, all of them in the function starts: one with a few, one with many.
python3 -I - "$root/usr/lib" <<'EOF' || exit 1
import struct, sys

def library(name, uuid, functions, body=(0x52800000, 0x11000400, 0xd65f03c0, 0xd503201f)):
    install = ("/usr/lib/" + name).encode() + b"\0"
    install = install.ljust((len(install) + 7) & ~7, b"\0")
    # mov w0, #n; add w0, w0, #1; ret; nop
    code = b"".join(struct.pack("<4I", body[0] and body[0] | (n % 65536) << 5, *body[1:]) for n in range(functions))
    text = 4096 + ((len(code) + 4095) & ~4095)
    starts = b"\x80\x20" + b"\x10" * (functions - 1) + b"\0"  # the first at 4096, then every 16 bytes
    starts = starts.ljust((len(starts) + 7) & ~7, b"\0")
    section = struct.pack("<16s16sQQ8I", b"__text", b"__TEXT", 4096, len(code), 4096, 4, 0, 0, 0x80000400, 0, 0, 0)
    commands = [
        struct.pack("<II16s4Q4I", 0x19, 72 + len(section), b"__TEXT", 0, text, 0, text, 5, 5, 1, 0) + section,
        struct.pack("<II16s4Q4I", 0x19, 72, b"__LINKEDIT", text, (len(starts) + 4095) & ~4095, text, len(starts), 1, 1, 0, 0),
        struct.pack("<6I", 0xd, 24 + len(install), 24, 0, 0x10000, 0x10000) + install,
        struct.pack("<II16s", 0x1b, 24, bytes([uuid] + [9] * 15)),
        struct.pack("<4I", 0x26, 16, text, len(starts)),
    ]
    header = struct.pack("<8I", 0xfeedfacf, 0x100000c, 0, 6, len(commands), sum(map(len, commands)), 0x85, 0)
    with open(sys.argv[1] + "/" + name, "wb") as f:
        f.write((header + b"".join(commands)).ljust(4096, b"\0") + code.ljust(text - 4096, b"\0") + starts)

library("libsmall.dylib", 1, 100)
library("liblarge.dylib", 2, 30000)
library("libnothing.dylib", 3, 1, (0, 0, 0, 0))  # udf #0: a block that is not kept
EOF

run() { "$aot" -v "$@" "$root" usr/lib/libsmall.dylib usr/lib/liblarge.dylib > "$work/out" 2>&1; }
sizes() { stat -c %s "$store"/*/*.aot 2>/dev/null | sort -n; }
written() { sizes | wc -l; }
no_leftovers() { [ -z "$(find "$store" -name '*.tmp.*')" ]; }

check "both libraries are translated" run
check "two files" [ "$(written)" = 2 ]
check "nothing else is left" no_leftovers
check "the summary" grep -q "^darling-aot: 2 libraries" "$work/out"
if [ "$(written)" != 2 ]; then
	cat "$work/out"
	exit 1
fi
build=$(ls "$store")

# A limit on the size of files that only the small library's keeps to, with one worker and with one for each library
limit=$(($(sizes | head -n 1) / 1024 + 64))
check "the large library's file is over the limit" [ $(($(sizes | tail -n 1) / 1024)) -gt $limit ]
for workers in 1 2; do
	(trap '' XFSZ; ulimit -f $limit; run -j$workers)
	check "one of two writes fails (-j$workers): an error" [ $? = 1 ]
	check "the library is named" grep -q "^darling-aot: usr/lib/liblarge.dylib: File too large" "$work/out"
	check "and the directory" grep -q "could not be written to $store/$build$" "$work/out"
	check "the other library has its file" [ "$(written)" = 1 ]
	check "no half file is left" no_leftovers
done

# Every run gives out the places in the area anew, so the files of the run before are removed.
check "both libraries again" run
check "two files again" [ "$(written)" = 2 ]
"$aot" -v "$root" usr/lib/libsmall.dylib > "$work/out" 2>&1
check "with one library, only its file is left" [ "$(written)" = 1 ]

# A library whose blocks are not kept has no file, as Cocoa and other umbrella frameworks: that is no error.
"$aot" -v "$root" usr/lib/libsmall.dylib usr/lib/libnothing.dylib > "$work/out" 2>&1
check "a library without translations is no error" [ $? = 0 ]
check "it was looked at" grep -q "^usr/lib/libnothing.dylib: 1 seeds" "$work/out"
check "the other library has its file" [ "$(written)" = 1 ]
check "nothing else is left" no_leftovers

# The store cannot be made or written: an error that names it, before any translation.
refused() { # refused <directory in the message>
	run
	[ $? = 1 ] && grep -q "^darling-aot: cannot write to $1: " "$work/out" && ! grep -q "seeds\|libraries, " "$work/out"
}
rm -r "$store"
echo x > "$store"
check "a file in the store's place" refused "$store"
rm "$store"
mv "$root/private/var/db" "$root/private/var/away"
echo x > "$root/private/var/db"
check "a file in place of the directory above it" refused "$store"
rm "$root/private/var/db"
mv "$root/private/var/away" "$root/private/var/db"
if [ "$(id -u)" != 0 ]; then
	mkdir "$store"
	chmod 555 "$store"
	check "no right to write to the store" refused "$store"
	chmod 755 "$store"
	mkdir "$store/$build"
	echo x > "$store/$build/old.aot"
	chmod 555 "$store/$build"
	check "an old directory of this build that cannot be replaced" refused "$store/$build"
	chmod 755 "$store/$build"
fi
check "afterwards it works again" run
check "two files again" [ "$(written)" = 2 ]

[ $failures -eq 0 ] && echo PASS
exit $((failures != 0))
