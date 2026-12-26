#!/bin/bash
# T1a-arm64: build and run the arm64 exec-mapping spike. Output goes to $OUT (default build-macos/t1a-arm64).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/t1a-arm64}"
mkdir -p "$OUT"
SDK="$(xcrun --show-sdk-path)"
IMGCC=(clang -arch arm64 -O1 -fno-stack-protector -ffreestanding -nostdlib -I "$REPO/src/startup/mldr/macos" -static)

CHILD=""
trap '[ -n "$CHILD" ] && kill "$CHILD" 2>/dev/null || true' EXIT

cat > "$OUT/ent.plist" <<'EOF'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>com.apple.security.get-task-allow</key><true/></dict></plist>
EOF

img() { # name, define, entry, base
	"${IMGCC[@]}" "-D$2" "-Wl,-e,_$3" "-Wl,-image_base,$4" -Wl,-pagezero_size,0x4000 "$HERE/images.c" -o "$OUT/$1"
	codesign -s - -f "$OUT/$1"
}
img imga IMG_A a_entry 0x10000000000
img imgb IMG_B b_entry 0x10100000000
img img_low IMG_A a_entry 0x300000000   # outside the guest window

# dynamic exe (kernel rejects static arm64), own entry point, libSystem linked only so dyld accepts it
clang -arch arm64 -O1 -fno-stack-protector -ffreestanding -nostdlib -I "$REPO/src/startup/mldr/macos" -Wl,-e,_start \
	-L"$SDK/usr/lib" -lSystem "$HERE/launcher.c" -o "$OUT/launcher"
codesign -s - -f --entitlements "$OUT/ent.plist" "$OUT/launcher"

echo "== run"
"$OUT/launcher" "$OUT/imga" "$OUT/imgb" | tee "$OUT/run.out"
grep -qx "a data ok" "$OUT/run.out"
grep -qx "b data ok" "$OUT/run.out"

echo "== negative inputs must exit 1 with a message, never crash"
expect_reject() { # name, expected stderr substring, args...
	local name="$1" want="$2"; shift 2
	local rc=0
	"$OUT/launcher" "$@" > /dev/null 2> "$OUT/neg.err" || rc=$?
	if [ "$rc" -ne 1 ] || ! grep -q "$want" "$OUT/neg.err"; then
		echo "FAIL: $name rc=$rc stderr=$(cat "$OUT/neg.err")"; exit 4
	fi
	echo "  ok: $name"
}
expect_reject "outside guest window" "outside guest window" "$OUT/img_low" "$OUT/imgb"
expect_reject "missing file" "open failed" "$OUT/nonexistent" "$OUT/imgb"
head -c 100 "$OUT/imga" > "$OUT/trunc"
expect_reject "truncated file" "exceed header" "$OUT/trunc" "$OUT/imgb"
printf 'not a macho file at all, just text padding to exceed header size....' > "$OUT/junk"
expect_reject "bad magic" "not arm64" "$OUT/junk" "$OUT/imgb"
cp "$OUT/imga" "$OUT/cmdsize0"
printf '\0\0\0\0' | dd of="$OUT/cmdsize0" bs=1 seek=36 conv=notrunc 2>/dev/null
expect_reject "cmdsize 0" "bad cmdsize" "$OUT/cmdsize0" "$OUT/imgb"
expect_reject "same image twice (segment overlap)" "overlaps another" "$OUT/imgb" "$OUT/imgb"

for spec in "wx:writable+executable" "unaligned:unaligned segment" "beyond_eof:beyond end of file" "bad_thread:bad LC_UNIXTHREAD" "entry_nonexec:entry not inside"; do
	kind="${spec%%:*}"; want="${spec#*:}"
	python3 -I "$HERE/mutate.py" "$kind" "$OUT/imga" "$OUT/mut_$kind"
	expect_reject "crafted $kind" "$want" "$OUT/mut_$kind" "$OUT/imgb"
done

echo "== quirk_exec_mmap (pins the QUIRK in launcher.c)"
clang -arch arm64 "$HERE/quirk_exec_mmap.c" -o "$OUT/quirk_exec_mmap"
"$OUT/quirk_exec_mmap" "$OUT/imga"

echo "== region check (lldb)"
"$OUT/launcher" "$OUT/imga" "$OUT/imgb" 8 > "$OUT/sleeper.out" 2> "$OUT/sleeper.err" &
CHILD=$!
for _ in $(seq 1 50); do grep -q "launcher: done" "$OUT/sleeper.err" && break; sleep 0.1; done
lldb --batch -p "$CHILD" -o "memory region --all" -o "detach" 2> "$OUT/lldb.err" | grep -E '^\[0x' > "$OUT/regions.txt" || true
wait "$CHILD" || true; CHILD=""
test -s "$OUT/regions.txt" || { echo "FAIL: no region listing (lldb attach failed?)"; cat "$OUT/lldb.err"; exit 2; }
grep -q '^\[0x0000010000000000-0x[0-9a-f]*) r-x$' "$OUT/regions.txt"
grep -q '^\[0x0000010100000000-0x[0-9a-f]*) r-x$' "$OUT/regions.txt"
echo "regions: $(wc -l < "$OUT/regions.txt") (host libSystem is mapped by dyld in this process; arm64 launcher cannot be dyld-free)"
echo "T1a-arm64 OK"
