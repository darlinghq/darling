#!/bin/bash
# T1a: build and run the exec-mapping spike. Output goes to $OUT (default: build-macos/t1a in the repo).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/t1a}"
mkdir -p "$OUT"
CC=(clang -arch x86_64 -O1 -fno-stack-protector -ffreestanding -nostdlib -I "$REPO/src/startup/mldr/macos" -static)

CHILD=""
trap '[ -n "$CHILD" ] && kill "$CHILD" 2>/dev/null || true' EXIT

cat > "$OUT/ent.plist" <<'EOF'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>com.apple.security.get-task-allow</key><true/></dict></plist>
EOF

"${CC[@]}" -DIMG_A -Wl,-e,_a_entry -Wl,-image_base,0x200000000 -Wl,-pagezero_size,0x1000 "$HERE/images.c" -o "$OUT/imga"
"${CC[@]}" -DIMG_B -Wl,-e,_b_entry -Wl,-image_base,0x300000000 -Wl,-pagezero_size,0x1000 "$HERE/images.c" -o "$OUT/imgb"
# negative input: an image linked over the launcher itself
"${CC[@]}" -DIMG_A -Wl,-e,_a_entry -Wl,-image_base,0x7ff000000000 -Wl,-pagezero_size,0x1000 "$HERE/images.c" -o "$OUT/img_overlap"
"${CC[@]}" -Wl,-e,_start -Wl,-image_base,0x7ff000000000 "$HERE/launcher.c" -o "$OUT/launcher"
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
expect_reject "overlap with launcher" "outside guest window" "$OUT/img_overlap" "$OUT/imgb"
expect_reject "missing file" "open failed" "$OUT/nonexistent" "$OUT/imgb"
head -c 100 "$OUT/imga" > "$OUT/trunc"
expect_reject "truncated file" "exceed header" "$OUT/trunc" "$OUT/imgb"
printf 'not a macho file at all, just text padding to exceed header size....' > "$OUT/junk"
expect_reject "bad magic" "not x86_64" "$OUT/junk" "$OUT/imgb"
cp "$OUT/imga" "$OUT/cmdsize0"
printf '\0\0\0\0' | dd of="$OUT/cmdsize0" bs=1 seek=36 conv=notrunc 2>/dev/null
expect_reject "cmdsize 0" "bad cmdsize" "$OUT/cmdsize0" "$OUT/imgb"
expect_reject "same image twice (segment overlap)" "overlaps another" "$OUT/imgb" "$OUT/imgb"

echo "== region check (lldb; vmmap cannot attach to a dyld-less process)"
regions() { # pid -> number of regions, listing in $2
	lldb --batch -p "$1" -o "memory region --all" -o "detach" 2> "$2.err" | grep -E '^\[0x' > "$2" || true
}
"$OUT/launcher" "$OUT/imga" "$OUT/imgb" 8 > "$OUT/sleeper.out" &
CHILD=$!
for _ in $(seq 1 50); do grep -q "launcher: done" "$OUT/sleeper.out" && break; sleep 0.1; done
regions "$CHILD" "$OUT/regions.txt"
wait "$CHILD" || true; CHILD=""
test -s "$OUT/regions.txt" || { echo "FAIL: no region listing (lldb attach failed?)"; cat "$OUT/regions.txt.err"; exit 2; }
grep -q '^\[0x00007ff000000000-0x[0-9a-f]*) r-x __TEXT' "$OUT/regions.txt"
grep -q '^\[0x0000000200000000-0x[0-9a-f]*) r-x __TEXT' "$OUT/regions.txt"
grep -q '^\[0x0000000300000000-0x[0-9a-f]*) r-x __TEXT' "$OUT/regions.txt"
N=$(wc -l < "$OUT/regions.txt")

# control: an ordinary libSystem-linked x86_64 process must look very different under the same check
cat > "$OUT/ctl.c" <<'EOF'
#include <unistd.h>
int main(void){ sleep(8); return 0; }
EOF
clang -arch x86_64 "$OUT/ctl.c" -o "$OUT/ctl"
codesign -s - -f --entitlements "$OUT/ent.plist" "$OUT/ctl"
"$OUT/ctl" &
CHILD=$!
sleep 2
regions "$CHILD" "$OUT/regions_ctl.txt"
wait "$CHILD" || true; CHILD=""
NC=$(wc -l < "$OUT/regions_ctl.txt")
echo "regions: launcher=$N control(libSystem)=$NC"
# the launcher process has only the Rosetta baseline plus our three images
[ "$N" -lt 100 ] && [ "$NC" -gt 200 ] || { echo "FAIL: region counts do not separate launcher from libSystem control"; exit 3; }
echo "T1a OK"
