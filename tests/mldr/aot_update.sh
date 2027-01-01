#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
# aot_update.sh <darling-aot> <directory>: darling-aot --update with records of a small made-up shared cache in two
# files. When it translates and when it does not, and what is left after a stopped update and failed writes.
aot=$1 work=$(mktemp -d "$2/aot-update.XXXXXX") || exit 1
children=()
finish() { [ ${#children[@]} -eq 0 ] || kill "${children[@]}" 2>/dev/null; rm -rf "$work"; }
trap finish EXIT
failures=0
check() { # check <what> <command...>
	local what=$1
	shift
	"$@" || { echo "FAIL: $what"; failures=$((failures + 1)); }
}
dir=$work/records
mkdir -m 700 "$dir"

# make <file> <first byte of the UUID> <address> <blocks>: a cache file whose code is functions of 16 bytes, and
# their record. Prints the start of the names.
make() {
	python3 -I - "$dir" "$@" <<'EOF'
import os, struct, sys
directory, path, uuid, address, blocks = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4], 0), int(sys.argv[5])
uuid = bytes([uuid] + [7] * 15)
size = 1 << 20
header = b"dyld_v1   arm64\0" + struct.pack("<II", 0x68, 1) + bytes(64) + uuid
header += struct.pack("<QQQII", address, size, 0, 5, 5)
# mov w0, #n; add w0, w0, #1; ret; nop
code = b"".join(struct.pack("<4I", 0x52800000 | n % 65536 << 5, 0x11000400, 0xd65f03c0, 0xd503201f) for n in range(60000))
if not os.path.exists(path):
    with open(path, "wb") as f:
        f.write((header.ljust(4096, b"\0") + code).ljust(size, b"\0"))
stem = directory + "/" + uuid.hex() + "-100000c"
with open(stem + ".used", "wb") as f:
    f.write(b"".join(struct.pack("<Q", address + 4096 + 16 * n) for n in range(blocks)))
if os.path.lexists(stem + ".file"):
    os.unlink(stem + ".file")
os.symlink(path, stem + ".file")
print(os.path.basename(stem))
EOF
}
run() { "$aot" -v --update "$dir" > "$work/out" 2>&1; }
made() { ls "$dir"/*/"$1".aot > /dev/null 2>&1; }
identity() { stat -c %i "$dir/$build/$1.aot"; }

first=$(make "$work/cache" 1 0x180000000 1000)
second=$(make "$work/cache.01" 2 0x190000000 1000)
check "the first update" run
check "both files have translations" eval 'made "$first" && made "$second"'
build=$(basename "$(dirname "$(ls "$dir"/*/"$first".aot)")")
check "all blocks are translated" grep -q "1000 blocks recorded, 1000 translated" "$work/out"

before=$(identity "$first")
check "nothing to do" run
make "$work/cache" 1 0x180000000 1100 > /dev/null
check "a record that grew by a tenth" run
check "neither translated again" [ "$(identity "$first")" = "$before" ]
other=$(identity "$second")
make "$work/cache" 1 0x180000000 1300 > /dev/null
check "a record that grew by more than a fifth" run
check "only its new blocks are translated" grep -q "/cache: 300 more blocks recorded, 300 translated" "$work/out"
check "and only this file is written again" eval '[ "$(identity "$first")" != "$before" ] && [ "$(identity "$second")" = "$other" ]'
blocks() { python3 -I -c 'import struct, sys; print(struct.unpack("<Q", open(sys.argv[1], "rb").read(4096 + 136)[4096 + 128:])[0])' "$dir/$build/$1.aot"; }
check "the file has the old blocks and the new ones" [ "$(blocks "$first")" = 1300 ]
make "$work/cache" 1 0x180000000 2000 > /dev/null
check "a record that grew again" run
check "the file has all blocks" [ "$(blocks "$first")" = 2000 ]
before=$(identity "$first")
check "nothing to add" run
check "the file stays" [ "$(identity "$first")" = "$before" ]

# Nothing to add to: a file that is damaged, or its place is not known. Then everything is translated.
echo damaged > "$dir/$build/$first.aot"
make "$work/cache" 1 0x180000000 3000 > /dev/null
check "a damaged file" run
check "all blocks of all files are translated again" eval '[ "$(blocks "$first")" = 3000 ] && [ "$(identity "$second")" != "$other" ]'
other=$(identity "$second")
echo "24000 $(cut -d " " -f 2 "$dir/$build/$first.size")" > "$dir/$build/$first.size"
check "a file without a place" run
check "all are translated again then too" eval '[ "$(blocks "$first")" = 3000 ] && [ "$(identity "$second")" != "$other" ]'

# A cache file written again with the same UUID: the loader does not use the old translations.
before=$(identity "$first")
touch -d "2020-01-01" "$work/cache"
check "a cache file with another time" run
check "it is translated again" [ "$(identity "$first")" != "$before" ]

# Another cache at the same path: the record of the old one no longer has a file, the new one is translated.
rm "$work/cache"
third=$(make "$work/cache" 3 0x180000000 500)
before=$(identity "$first")
check "another UUID at the same path" run
check "the new cache has translations" made "$third"
check "the old one's are left alone" [ "$(identity "$first")" = "$before" ]

# Other builds' translations go, also those of caches without a record, while a process has them mapped; nothing else
# goes.
old=$dir/0123456789abcdef older=$dir/00000000000000aa unknown=$dir/fedcba9876543210
gone=ffffffffffffffffffffffffffffffff-100000c
mkdir "$old" "$older" "$unknown" "$dir/notes"
echo x | tee "$old/$third.aot" "$old/$third.size" "$old/$second.aot" "$old/$second.aot.tmp.12" "$older/$gone.aot" "$unknown/$third.aot" "$unknown/mine" "$dir/notes/$third.aot" > /dev/null
python3 -I -c 'import mmap, os, sys, time
f = open(sys.argv[1], "rb"); m = mmap.mmap(f.fileno(), 0, prot=mmap.PROT_READ); f.close()
print("mapped", flush=True)
while os.path.exists(sys.argv[1]): time.sleep(0.05)
print(m[0:1].decode(), flush=True)' "$old/$second.aot" > "$work/mapped" &
children+=($!)
for _ in $(seq 100); do [ -s "$work/mapped" ] && break; sleep 0.1; done
check "an update with files of other builds" run
check "the other builds' files and directories go" eval '[ ! -e "$old" ] && [ ! -e "$older" ] && [ ! -e "$unknown/$third.aot" ]'
check "files with other names stay" eval '[ -e "$unknown/mine" ] && [ -e "$dir/notes/$third.aot" ]'
check "this build's files stay" eval 'made "$second" && made "$third"'
[ ! -e "$old/$second.aot" ] || kill "${children[@]}"
wait "${children[@]}"; children=()
check "a process keeps what it has mapped" [ "$(tail -n 1 "$work/mapped")" = x ]

# Stopped at any point: no half file under a final name, and the next update does the rest.
make "$work/cache" 3 0x180000000 60000 > /dev/null
make "$work/cache.01" 2 0x190000000 60000 > /dev/null
stopped=0
for delay in 0.02 0.05 0.1 0.2 0.4 0.8; do
	rm -f "$dir/$build"/*
	"$aot" --update "$dir" > /dev/null 2>&1 &
	pid=$!
	sleep $delay
	kill -9 $pid 2>/dev/null && stopped=$((stopped + 1))
	wait $pid 2>/dev/null
done
check "an update was stopped at least once" [ $stopped -gt 0 ]
rm -f "$dir/$build"/*
echo half > "$dir/$build/$third.aot.tmp.4000000"
check "the update after a stopped one" run
check "it translates what is missing" eval 'made "$second" && made "$third"'
check "it leaves no temporary files" eval '! ls "$dir/$build" | grep -q tmp'

# The disk is full while the file is written: no file, and the old one stays.
rm "$dir/$build/$third.size"
before=$(identity "$third")
(trap '' XFSZ; ulimit -f 64; run)
check "a failed write is reported" [ $? -ne 0 ]
check "the old translations stay" [ "$(identity "$third")" = "$before" ]
check "a failed write leaves no temporary files" eval '! ls "$dir/$build" | grep -q tmp'
check "the update after a failed write" run
check "it translates again" [ "$(identity "$third")" != "$before" ]

# Two at once: one does the work, the other leaves it to that one.
rm -f "$dir/$build"/*
"$aot" -v --update "$dir" > "$work/one" 2>&1 &
a=$!
"$aot" -v --update "$dir" > "$work/two" 2>&1 &
b=$!
wait $a; ra=$?
wait $b; rb=$?
check "two updates at once" [ $ra -eq 0 -a $rb -eq 0 ]
check "each file is translated once" [ "$(cat "$work/one" "$work/two" | grep -c ' translated, ')" = 2 ]

# The translations' directory cannot be made: an error that names it, before any translation.
mv "$dir/$build" "$work/away"
echo x > "$dir/$build"
check "a file in the directory's place is an error" eval '! run'
check "the error names it" grep -q "^darling-aot: cannot write to $dir/$build: " "$work/out"
check "nothing is translated" eval '! grep -q "blocks recorded" "$work/out"'
rm "$dir/$build"
mv "$work/away" "$dir/$build"

# Not a private directory
chmod 755 "$dir"
check "a directory others can read is refused" eval '! run'

if unshare -rm true 2>/dev/null; then
	chmod 700 "$dir"
	cat > "$work/small.sh" <<'EOF'
mount -t tmpfs -o size=64m,mode=700 none "$3" && cp -a "$2"/*.used "$2"/*.file "$3" && "$1" -v --update "$3" && ! ls "$3"/*/*.aot 2>/dev/null
EOF
	mkdir "$work/small"
	check "little free space: nothing is written" unshare -rm bash "$work/small.sh" "$aot" "$dir" "$work/small" > "$work/small.out" 2>&1
	check "and the reason is given" grep -q "not enough free space" "$work/small.out"
else
	echo "no user namespaces: the check with a small disk is left out"
fi
[ $failures -eq 0 ] && echo PASS
exit $((failures != 0))
