#!/bin/bash
# The private libSystem.B.dylib replaces the host's. Sourced by run.sh or run alone;
# LIBSYS_DIR, DRIVER_SRC and DRIVER_DEFS redirect sources for the probes in libsystem_probes.sh.
set -euo pipefail
if [ -z "${HERE:-}" ]; then
	HERE="$(cd "$(dirname "$0")" && pwd)"
	REPO="$(cd "$HERE/../../.." && pwd)"
	[ ! -x "$REPO/tests/mldr/macos/check_licence_hygiene.sh" ] || "$REPO/tests/mldr/macos/check_licence_hygiene.sh" --staged --repo "$REPO"
	OUT="${OUT:-$REPO/build-macos/tests}"
	MLDR="${MACHO_MAP_DIR:-$REPO/src/startup/mldr/macos}"
	mkdir -p "$OUT"
	[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
	SDK="$(xcrun --show-sdk-path)"
	cat > "$OUT/ent.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>com.apple.security.get-task-allow</key><true/></dict></plist>
PLIST
	LIBSYS_STANDALONE=1
fi
LIBSYS_DIR="${LIBSYS_DIR:-$REPO/src/startup/mldr/macos/libsystem}"
export MUSL="${MUSL:-$REPO/build-macos/musl}" # the C library sources build.sh compiles in (fetched once, pinned)
DRIVER_SRC="${DRIVER_SRC:-$HERE/libsystem_driver.c}"

. "$HERE/libsystem_bsd.sh"

# libsys_build VARIANT: dylib, guest hello, reference hello and launcher into $OUT/libsystem/VARIANT.
# Every step ends in `|| return 1`: the caller sits in an `||` context where set -e is off.
libsys_build() {
	local d="$OUT/libsystem/$1" f
	rm -rf "$d"; mkdir -p "$d/tbd" || return 1
	"$LIBSYS_DIR/build.sh" "$LIBSYS_DIR" "$d" || return 1
	[ -s "$d/libSystem.B.dylib" ] || return 1
	# The guest links the real stub .tbd (our own text): ld64 records its install name.
	cp "$REPO/src/startup/mldr/macos/libsystem/libSystem.tbd" "$d/tbd/libSystem.tbd" || return 1
	clang -arch arm64 -O1 -fno-stack-protector -ffreestanding -fno-builtin -nostdlib -Wl,-e,_main -Wl,-headerpad,0x1000 \
		-Wl,-no_fixup_chains -Wl,-bind_at_load -L"$d/tbd" -lSystem "$HERE/libsystem_hello.c" -o "$d/hello" || return 1
	# a guest whose dependency has no entry in the driver's table
	sed 's#/usr/lib/libSystem.B.dylib#/usr/lib/libother.dylib#' "$d/tbd/libSystem.tbd" > "$d/tbd/libother.tbd" || return 1
	clang -arch arm64 -O1 -fno-stack-protector -ffreestanding -fno-builtin -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -Wl,-bind_at_load \
		-L"$d/tbd" -lother "$HERE/libsystem_hello.c" -o "$d/hello_other" || return 1
	# the D0 reference: same source, host libSystem, entry is still main
	clang -arch arm64 -O1 -fno-builtin -Wl,-e,_main "$HERE/libsystem_hello.c" -o "$d/hello_ref" || return 1
	python3 -I "$HERE/libsystem_craft.py" "$d/hello" "$d/hello_dup" || return 1
	codesign -s - -f "$d/hello" "$d/hello_other" "$d/hello_ref" "$d/hello_dup" 2> /dev/null || return 1
	# a second dylib with a different install name: the "wrong path" negative control
	cp "$d/libSystem.B.dylib" "$d/libother.dylib" || return 1
	install_name_tool -id /usr/lib/libother.dylib "$d/libother.dylib" 2> /dev/null || return 1
	codesign -s - -f "$d/libother.dylib" 2> /dev/null || return 1
	libsys_bsd_build "$d" || return 1
	local cflags=(-arch arm64 -O1 -fno-stack-protector -ffreestanding -fno-builtin -I"$MLDR" -I"$REPO/src/startup/mldr" ${DRIVER_DEFS:-})
	for f in "$MLDR/macho_map.c" "$MLDR/gmem.c" "$MLDR/binder.c" "$DRIVER_SRC"; do
		clang "${cflags[@]}" -Wall -Werror -c "$f" -o "$d/$(basename "$f" .c).o" || return 1
	done
	clang -arch arm64 -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$d"/macho_map.o "$d"/gmem.o "$d"/binder.o \
		"$d/$(basename "$DRIVER_SRC" .c).o" -o "$d/launcher" || return 1
	codesign -s - -f --entitlements "$OUT/ent.plist" "$d/launcher" 2> /dev/null || return 1
}

# run_guest D ARGS...: guest under the launcher with a watchdog; stdout to $d/out, stderr to $d/err, rc printed
run_guest() { local d="$1"; shift; perl -e 'alarm 10; exec @ARGV' "$d/launcher" "$d/hello" "$d/libSystem.B.dylib" "$@" > "$d/out" 2> "$d/err"; }
run_ref() { local d="$1"; shift; perl -e 'alarm 10; exec @ARGV' "$d/hello_ref" "$@" > "$d/ref.out" 2> "$d/ref.err"; }

# libsys_check VARIANT: functional proof, D0 comparison; returns 1 on the first failed expectation
libsys_check() {
	local d="$OUT/libsystem/$1" rc=0 rrc=0 args
	for args in "0" "0 7" "0 0" "0.5"; do
		rc=0; rrc=0
		# shellcheck disable=SC2086
		run_guest "$d" $args || rc=$?
		# shellcheck disable=SC2086
		run_ref "$d" $args || rrc=$?
		[ "$rrc" = "$(echo "$args" | awk '{print ($2=="" ? 0 : $2)}')" ] || { echo "reference rc=$rrc for args '$args'"; return 1; }
		[ "$rc" = "$rrc" ] || { echo "rc differs for '$args': launcher $rc, host $rrc: $(cat "$d/err")"; return 1; }
		cmp -s "$d/out" "$d/ref.out" || { echo "stdout differs for '$args': launcher '$(cat "$d/out")', host '$(cat "$d/ref.out")'"; return 1; }
		[ "$(cat "$d/out")" = "hello from the guest" ] || { echo "unexpected stdout '$(cat "$d/out")'"; return 1; }
	done
	# nanosleep honours tv_nsec: 0.5 s is about half a second, not zero and not seconds
	local ms; ms=$(perl -MTime::HiRes=time -e '$t = time; system(@ARGV); open($o, ">&=3"); printf $o "%d", (time - $t) * 1000' \
		"$d/launcher" "$d/hello" "$d/libSystem.B.dylib" 0.5 3>&1 > /dev/null 2> /dev/null)
	[ "$ms" -ge 400 ] && [ "$ms" -le 3000 ] || { echo "sleep of 0.5 s took $ms ms (want 400 to 3000)"; return 1; }
	return 0
}

run_libsystem() {
	local d="$OUT/libsystem/main"
	echo "===== libsystem (arm64)"
	libsys_build main
	echo "== link-time facts"
	[ "$(otool -L "$d/hello" | tail -n +2 | wc -l | tr -d ' ')" = 1 ] || { echo "FAIL: hello has other than one dependency"; otool -L "$d/hello"; exit 5; }
	otool -L "$d/hello" | grep -q '^	/usr/lib/libSystem.B.dylib ' || { echo "FAIL: hello does not name /usr/lib/libSystem.B.dylib"; exit 5; }
	[ "$(otool -L "$d/libSystem.B.dylib" | tail -n +2 | wc -l | tr -d ' ')" = 1 ] || { echo "FAIL: private libSystem has dependencies"; exit 5; } # only its own id
	otool -D "$d/libSystem.B.dylib" | tail -1 | grep -qx '/usr/lib/libSystem.B.dylib' || { echo "FAIL: install name"; exit 5; }
	[ "$(nm -gU "$d/libSystem.B.dylib" | awk '{print $3}' | LC_ALL=C sort | tr '\n' ' ')" = "$LIBSYS_EXPORTS " ] || { echo "FAIL: export set differs"; nm -gU "$d/libSystem.B.dylib"; exit 5; }
	if nm -u "$d/libSystem.B.dylib" | grep -q .; then echo "FAIL: private libSystem has undefined symbols"; exit 5; fi
	# the in-launcher mapper has no rebase or bind step: the image must carry no fixups at all
	[ -z "$(dyld_info -fixups "$d/libSystem.B.dylib" | sed -n '/^ *segment/,$p' | tail -n +2)" ] || { echo "FAIL: private libSystem has fixups"; dyld_info -fixups "$d/libSystem.B.dylib"; exit 5; }
	echo "  ok: hello depends only on /usr/lib/libSystem.B.dylib; our dylib has that install name, exactly the listed exports (the C library, program variables and the BSD stubs), no imports, no dependencies, no rebase or bind opcodes"
	if [ -n "$(nm -u "$d/macho_map.o" "$d/binder.o" "$d/libsystem_driver.o" | grep '^ *_' | grep -v '_macho_\|_binder_\|_gmem_')" ]; then echo "FAIL: launcher objects use host libc"; exit 5; fi

	echo "== D0: stdout and exit status equal to the host-libSystem build (4 argument sets), errno path inside the guest"
	libsys_check main || { echo "FAIL: $?"; exit 4; }
	echo "  ok: launcher and host agree, guest-side checks (getpid, EBADF/errno, write length, nanosleep) pass"

	echo "== negative controls: loud failure"
	local rc
	neg() { # name, expected stderr substring, command...
		local name="$1" want="$2"; shift 2
		rc=0; perl -e 'alarm 10; exec @ARGV' "$@" > /dev/null 2> "$d/neg.err" || rc=$?
		if [ "$rc" -ne 1 ] || ! grep -qF "$want" "$d/neg.err"; then echo "FAIL: $name rc=$rc stderr=$(cat "$d/neg.err")"; exit 4; fi
		echo "  ok: $name"
	}
	neg "binder told a dylib with another install name" "bind ordinal names a dylib that is not loaded" "$d/launcher" "$d/hello" "$d/libother.dylib"
	neg "binder told a missing path" "open failed" "$d/launcher" "$d/hello" "$d/nonexistent.dylib"
	neg "guest listing a dependency twice" "duplicate dependency /usr/lib/libSystem.B.dylib" "$d/launcher" "$d/hello_dup" "$d/libSystem.B.dylib"
	neg "dependency without a table entry" "no mapping for dependency /usr/lib/libother.dylib" "$d/launcher" "$d/hello_other" "$d/libSystem.B.dylib"

	echo "== strip_dep.py on crafted inputs"
	python3 -I "$HERE/libsystem_strip_test.py" "$LIBSYS_DIR/strip_dep.py"
	echo "== region check (lldb): guest never maps a host system dylib"
	"$d/launcher" "$d/hello" "$d/libSystem.B.dylib" 30 > "$d/sleep.out" 2> "$d/sleep.err" &
	CHILD=$!
	for _ in $(seq 1 100); do grep -q "hello from the guest" "$d/sleep.out" && break; sleep 0.1; done
	grep -q "hello from the guest" "$d/sleep.out" || { echo "FAIL: guest never printed"; exit 2; }
	lldb --batch -p "$CHILD" -o "memory region --all" -o "image list" -o "detach" 2> "$d/lldb.err" > "$d/lldb.out" || true
	kill "$CHILD" 2> /dev/null || true; wait "$CHILD" 2> /dev/null || true; CHILD="" # the guest sleeps 30 s, we are done with it
	grep -E '^\[0x' "$d/lldb.out" > "$d/regions.txt" || true
	test -s "$d/regions.txt" || { echo "FAIL: no region listing (lldb attach failed?)"; cat "$d/lldb.err"; exit 2; }
	python3 -I "$HERE/libsystem_regions.py" "$d/sleep.err" "$d/regions.txt" "$d/lldb.out"
	run_libsystem_bsd
	. "$HERE/libsystem_probes.sh"
	run_libsystem_probes
	echo "libsystem OK"
}

if [ -n "${LIBSYS_STANDALONE:-}" ]; then
	CHILD=""; trap '[ -n "$CHILD" ] && kill "$CHILD" 2>/dev/null || true' EXIT
	run_libsystem
fi
