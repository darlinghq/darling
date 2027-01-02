# SPDX-License-Identifier: GPL-3.0-only
# The ppc leg of hostlib_run.sh (sourced): stub, guest and ppcg_host built with HL_BRIDGE_TEST, run on every core of
# ppcg_host, the output equal to the golden and the bridge-only cases equal to the lines below.

# What only a bridge can answer (hostlib_guest.c, hg_bridge_cases): a bad guest pointer is the bridge's TH_E_FAULT (-8) and
# the provider never runs, so the out value stays as the guest had it; CR0.SO stays set across a call.
PPC_EXTRAS='rects 17 rc=fffffffc deadbeef 00000000
fault: unmapped buffer rc=fffffff8 deadbeef 00000000
fault: window edge rc=fffffff8 deadbeef 00000000
fault: over-length rc=fffffff8 deadbeef 00000000
fault: partly mapped rc=fffffff8 deadbeef 00000000
fault: end past 32 bits rc=fffffff8 deadbeef 00000000
fault: unmapped out pointer rc=fffffff8 00000000 00000000
fault: read-only output rc=fffffff8 00000000 00000000
fault: output across a read-only page rc=fffffff8 00000000 00000000
fault: slot past the table rc=fffffff8 00000000 00000000
fault: last slot of the range rc=fffffff8 00000000 00000000
regs: result and out rc=00000000 fffffff5 00000000
regs: cr rc=abcd1234 00000000 00000000
regs: ctr xer lr rc=11220000 a0000000 33440000
regs: r13 rc=00000000 00000000 00000000
regs: the others rc=00000000 00000000 00000000
after the faults rc=00000000 00000003 00000000
so kept 00000001 rc=00000000 out=0000002a'
# the guest makes 35 traps and system calls (two of them mmap and mprotect), one write and one exit
PPC_SYSCALLS=37

# why a host ended: the last line of what it wrote to stderr (a die() says its reason last), at most 300 bytes
errwhy() { tail -n 1 "$1" | head -c 300; }

ppc_build_host() { # OUT [extra cc flags for trivial.c] [extra -D for ppcg_host.c] [1: the m68k_bridge table opens the classic provider]
	local out="$1" tdef="${2:-}" hdef="${3--DHL_BRIDGE_TEST}" real="${4:-}" src="$ROOT/tests/mldr/macos/ppcguest" p="$ROOT/src/startup/mldr/emu/ppc"
	local inc=(-I"$p" -I"$MH" -I"$ROOT/src/startup/mldr") f objs=() m68k=()
	# a host whose m68k_bridge table opens the classic provider: its headers (M68K_BRIDGE_INC, and the engine's one folder up); the
	# provider is M68K_PROVIDER_OBJS (classic's own objects and libraries) or, in a test, the stand-in with its own m68kb_open
	if [ -n "$real" ]; then
		hdef="$hdef -DHL_BRIDGE_M68K"; m68k=(-I"$M68K_INC" -I"$M68K_INC/..")
		inc+=("${m68k[@]}")
	fi
	mkdir -p "$out/o"
	for f in macho_map gmem binder guest_sys ppc_mach; do # the first three are freestanding in the CMake build, the others are not
		local fl=(); case "$f" in macho_map|gmem|binder) fl=(-fno-builtin -ffreestanding -fno-stack-protector) ;; esac
		cc -arch "$HOST_ARCH" -O3 ${fl[@]+"${fl[@]}"} "${inc[@]}" -c -o "$out/o/$f.o" "$MH/$f.c"
		objs+=("$out/o/$f.o")
	done
	cc -arch "$HOST_ARCH" -O3 -Wall -Wextra -DFMT_SHARED -DUSE_SIGACTION_ON_APPLE=1 -D_M_ARM_64=1 $hdef "${inc[@]}" -c -o "$out/o/ppcg_host.o" "$src/ppcg_host.c"
	objs+=("$out/o/ppcg_host.o")
	if [ -n "$hdef" ]; then
		for f in hl_flat hl_abi hl_host hl_bind; do
			cc -arch "$HOST_ARCH" -O2 -Wall -Wextra $hdef -c -o "$out/o/$f.o" "$MH/hostlib/$f.c"
			objs+=("$out/o/$f.o")
		done
		case "$hdef" in *HL_BRIDGE_TEST*) # the trivial test library is only in a test host
			cc -arch "$HOST_ARCH" -O2 -Wno-missing-field-initializers -c -o "$out/o/gen_trivial.o" "$HERE/gen/trivial.c"
			cc -arch "$HOST_ARCH" -O2 $tdef -c -o "$out/o/trivial.o" "$HERE/trivial.c"
			objs+=("$out/o/gen_trivial.o" "$out/o/trivial.o") ;;
		esac
		cc -arch "$HOST_ARCH" -O2 -Wno-missing-field-initializers -c -o "$out/o/gen_m68k.o" "$ROOT/src/startup/mldr/emu/hostlib/gen/m68k_bridge.c"
		objs+=("$out/o/gen_m68k.o")
		if [ -n "$real" ] && [ -n "${M68K_PROVIDER_OBJS:-}" ]; then objs+=($M68K_PROVIDER_OBJS)
		else
			case "$hdef" in *HL_BRIDGE_TEST*) ;; *) echo "FAIL: a host without the test table needs the provider: M68K_PROVIDER_OBJS" >&2; return 2 ;; esac
			cc -arch "$HOST_ARCH" -O2 -Wall -Wextra ${M68K_FLAT_FLAGS[@]+"${M68K_FLAT_FLAGS[@]}"} ${real:+-DM68K_FAKE_OPEN ${m68k[@]+"${m68k[@]}"}} \
				-c -o "$out/o/m68k_fake.o" "$HERE/m68k_fake.c"
			objs+=("$out/o/m68k_fake.o")
		fi
	fi
	c++ -arch "$HOST_ARCH" -o "$out/ppcg_host" "${objs[@]}" "$PPC_LIBS/darwin_ppc.cpp.o" "$PPC_LIBS/libdolphin-ppc.a" \
		"$FMT_DIR/libfmt.dylib" -Wl,-rpath,"$FMT_DIR"
	codesign -s - -f "$out/ppcg_host" 2> /dev/null
}

# The classic lane's header, when there is one (M68K_BRIDGE_INC, or the tree's own): the stand-in is then built against it.
M68K_FLAT_FLAGS=() M68K_INC=""
if [ -n "${M68K_BRIDGE_INC:-}" ]; then # named on purpose: both headers must be there, or there is no quiet fall-back to the tree's own
	for h in m68k_bridge.h m68k_bridge_flat.h; do [ -f "$M68K_BRIDGE_INC/$h" ] || { echo "FAIL: no $h in M68K_BRIDGE_INC=$M68K_BRIDGE_INC" >&2; exit 2; }; done
	M68K_INC="$M68K_BRIDGE_INC"
elif [ -f "$ROOT/src/startup/mldr/emu/m68k/macos/m68k_bridge_flat.h" ]; then M68K_INC="$ROOT/src/startup/mldr/emu/m68k/macos"; fi
[ -z "$M68K_INC" ] || M68K_FLAT_FLAGS=(-DM68K_FLAT_H -I"$M68K_INC")

# The second table: a ppc guest calls all eleven functions of m68k_bridge through the real stub (m68k_stub.sh), the stand-in answers
# them and logs them, and the guest's output and the call log must equal those of the same guest natively; then the numbers no
# table owns. Args: the bridge host, the ppc tool prefix, the guest ppc flags.
leg_ppc_m68k() {
	local H="$1" T="$2" PZ="$3" o="$D/ppc/m68k" core
	mkdir -p "$o"
	cc_host -dynamiclib -o "$o/libm68k_bridge.dylib" "$HERE/m68k_fake.c"
	cc_host -DHG_ARCH_H='"hostlib_guest_native.h"' -I"$HERE" -o "$o/guest_native" "$HERE/m68k_guest.c" "$o/libm68k_bridge.dylib"
	M68K_FAKE_LOG="$o/calls.golden" "$o/guest_native" > "$o/golden.txt"
	[ "$(cat "$o/golden.txt" "$o/calls.golden" | wc -l | tr -d " ")" = 44 ] || { bad "m68k: the native golden has the wrong size"; return; }
	if [ -n "$M68K_INC" ]; then
		# Both commands refuse an OUTDIR inside classic's sources, and create nothing there. The folder is the test's own: two copies
		# of the headers, so that a defect that does write (a planted one) never writes into classic's sources.
		local dummy="$o/classic_dummy/macos" up
		mkdir -p "$dummy"; cp "$M68K_INC/m68k_bridge.h" "$M68K_INC/m68k_bridge_flat.h" "$dummy/"
		ln -sfn "$dummy" "$o/classic_link"
		refuse_inside() { # LABEL OUTDIR [CWD]: one command per script; OUTDIR is relative to CWD
			local label="$1" out="$2" cwd="${3:-$o}" sc st chk="$2"
			case "$out" in /*) ;; *) chk="$cwd/$out" ;; esac
			for sc in m68k_stub m68k_host; do
				st=0
				(cd "$cwd" && LD64="$T-ld" M68K_BRIDGE_INC="$dummy" M68K_PROVIDER_OBJS=x bash "$HERE/$sc.sh" "$out") > /dev/null 2>&1 || st=$?
				if [ "$st" = 2 ] && [ ! -e "$chk" ]; then ok "$sc.sh refuses an OUTDIR inside classic's sources ($label)"
				else bad "$sc.sh: OUTDIR inside classic's sources ($label): status $st"; fi
			done
		}
		refuse_inside "under the folder" "$dummy/out_of_bounds"
		refuse_inside "under its parent" "$dummy/../out_of_bounds"
		refuse_inside "through a link" "$o/classic_link/out_of_bounds"
		refuse_inside "a relative path" "out_of_bounds" "$dummy"
		up="$(printf '%s' "$dummy" | tr 'a-z' 'A-Z')" # the same folder, spelled in another case (on a disk that does not tell them apart)
		if [ -d "$up" ] && [ "$up" != "$dummy" ]; then refuse_inside "another spelling in upper case" "$up/out_of_bounds"; fi
	fi
	local stub; stub="$(LD64="$T-ld" bash "$HERE/m68k_stub.sh" "$o/stub")"
	"$T-gcc" -O2 -fPIC -fno-common -fno-stack-protector -ffreestanding -fno-builtin -nostdinc -Wall -Wextra -Werror \
		-DHG_ARCH_H='"hostlib_guest_ppc.h"' -I"$HERE" -c -o "$o/guest.o" "$HERE/m68k_guest.c"
	"$T-ld" -arch ppc -macosx_version_min 10.5 -e start -pagezero_size "$PZ" -o "$o/guest" "$D/ppc/crt.o" "$o/guest.o" "$stub"
	{ cat "$o/golden.txt"; printf '%s\n' 'fault: past the eleven rc=fffffff8 out=00000000' 'fault: no such library rc=fffffff8 out=00000000' \
		'fault: end of library 1 rc=fffffff8 out=00000000' 'the provider was not run rc=00000001 out=00000000'; } > "$o/want.txt"
	{ cat "$o/calls.golden"; printf '%s\n' 'm68kb_clock_sync 7e57c0de' 'm68kb_clock_sync 7e57c0de'; } > "$o/want_calls.txt"
	for core in ${CORES:-interpreter cached jit}; do
		local st=0
		rm -f "$o/calls.$core"
		M68K_FAKE_LOG="$o/calls.$core" DARLING_PPC_CORE=$core bound "$H" --dylib /usr/lib/libm68k_bridge.dylib="$stub" "$o/guest" > "$o/out.$core" 2> "$o/err.$core" || st=$?
		if [ "$st" = 0 ] && cmp -s "$o/out.$core" "$o/want.txt"; then ok "m68k_bridge $core: all eleven functions, outs and error results equal the native golden; the unowned numbers are HL_E_FAULT"
		else bad "m68k_bridge $core: status $st; $(errwhy "$o/err.$core"); diff: $(diff "$o/want.txt" "$o/out.$core" | head -6 | tr '\n' '|')"; fi
		cmp -s "$o/calls.$core" "$o/want_calls.txt" && ok "m68k_bridge $core: the provider got the same arguments, in the same order, and no call for an unowned number" \
			|| bad "m68k_bridge $core: the call log differs: $(diff "$o/want_calls.txt" "$o/calls.$core" | head -6 | tr '\n' '|')"
	done
	# the same guest on a host whose m68k_bridge table opens the classic provider (HL_BRIDGE_M68K): the window it is handed must meet
	# the provider's rules (ppcg_window_check.h runs first), and the stand-in's m68kb_open says it got a usable one
	if [ -z "$M68K_INC" ]; then echo "SKIPPED: the HL_BRIDGE_M68K host: no m68k_bridge.h (set M68K_BRIDGE_INC)"
	else
		ppc_build_host "$o/real" "" "-DHL_BRIDGE_TEST" 1
		{ echo "m68kb_open window-ok"; cat "$o/want_calls.txt"; } > "$o/want_calls_real.txt"
		# the same through the command a caller runs (m68k_host.sh): a host with the m68k_bridge table only, the stand-in as its provider
		local fo="$o/m68k_fake_open.o" cmdhost
		cc -arch "$HOST_ARCH" -O2 -Wall -Wextra "${M68K_FLAT_FLAGS[@]}" -DM68K_FAKE_OPEN -I"$M68K_INC" -I"$M68K_INC/.." -c -o "$fo" "$HERE/m68k_fake.c"
		if cmdhost="$(M68K_BRIDGE_INC="$M68K_INC" M68K_PROVIDER_OBJS="$fo" bash "$HERE/m68k_host.sh" "$o/cmdhost")"; then
			for core in ${CORES:-interpreter cached jit}; do
				local st=0
				rm -f "$o/calls.cmd.$core"
				M68K_FAKE_LOG="$o/calls.cmd.$core" DARLING_PPC_CORE=$core bound "$cmdhost" --dylib /usr/lib/libm68k_bridge.dylib="$stub" "$o/guest" > "$o/out.cmd.$core" 2> "$o/err.cmd.$core" || st=$?
				if [ "$st" = 0 ] && cmp -s "$o/out.cmd.$core" "$o/want.txt" && cmp -s "$o/calls.cmd.$core" "$o/want_calls_real.txt"; then
					ok "m68k_bridge $core (m68k_host.sh host): a host with this table only gives the guest the same answers"
				else bad "m68k_bridge $core (m68k_host.sh host): status $st; $(errwhy "$o/err.cmd.$core"); $(diff "$o/want.txt" "$o/out.cmd.$core" 2>&1 | head -4 | tr '\n' '|')"; fi
			done
		else bad "m68k_bridge (m68k_host.sh host): the command did not build a host"; fi
		for core in ${CORES:-interpreter cached jit}; do
			local st=0
			rm -f "$o/calls.real.$core"
			M68K_FAKE_LOG="$o/calls.real.$core" DARLING_PPC_CORE=$core bound "$o/real/ppcg_host" --dylib /usr/lib/libm68k_bridge.dylib="$stub" "$o/guest" > "$o/out.real.$core" 2> "$o/err.real.$core" || st=$?
			if [ "$st" = 0 ] && cmp -s "$o/out.real.$core" "$o/want.txt" && cmp -s "$o/calls.real.$core" "$o/want_calls_real.txt"; then
				ok "m68k_bridge $core: the host with the classic provider opens it on a window that meets its rules, and the guest sees the same"
			else bad "m68k_bridge $core (HL_BRIDGE_M68K host): status $st; $(errwhy "$o/err.real.$core"); $(diff "$o/want_calls_real.txt" "$o/calls.real.$core" 2>&1 | head -4 | tr '\n' '|')"; fi
		done
	fi

	# only the m68k_bridge stub verified: the trivial table's numbers are not the bridge's, and the library is no excuse for them
	printf 'extern int m68kb_clock_sync(unsigned); static int (*volatile f)(unsigned) = m68kb_clock_sync; int main(void) { f(0); register long r0 __asm__("r0") = 0x4442e000; __asm__ volatile("sc\\n\\tnop" : : "r"(r0) : "memory"); return 0; }\n' > "$o/tail68.c"
	"$T-gcc" -O2 -fPIC -ffreestanding -fno-builtin -nostdinc -c -o "$o/tail68.o" "$o/tail68.c"
	"$T-ld" -arch ppc -macosx_version_min 10.5 -e start -pagezero_size "$PZ" -o "$o/tail68" "$D/ppc/crt.o" "$o/tail68.o" "$stub"
	local st=0
	M68K_FAKE_LOG="$o/calls.tail" bound "$H" --dylib /usr/lib/libm68k_bridge.dylib="$stub" "$o/tail68" > /dev/null 2> "$o/err.tail68" || st=$?
	[ "$st" = 70 ] && grep -q "unsupported guest syscall 1145233408 " "$o/err.tail68" && ok "m68k_bridge: with only its stub verified, the trivial table's number exits 70" \
		|| bad "m68k_bridge: number of the unverified trivial table: status $st, $(errwhy "$o/err.tail68")"

	# a stub that carries another table's hash is refused, also when its functions are right
	python3 -I - "$stub" "$o/libm68k_other.dylib" "$(bash -c "head -1 '$DUMP' | cut -d' ' -f2")" "$(head -1 "$o/stub/m68k_bridge.dump" | cut -d' ' -f2)" <<'PY'
import sys
d = open(sys.argv[1], "rb").read()
mine, other = bytes.fromhex(sys.argv[4]), bytes.fromhex(sys.argv[3])
assert d.count(mine) == 1
open(sys.argv[2], "wb").write(d.replace(mine, other))
PY
	st=0
	bound "$H" --dylib /usr/lib/libm68k_bridge.dylib="$o/libm68k_other.dylib" "$o/guest" > /dev/null 2> "$o/err.other" || st=$?
	[ "$st" = 70 ] && grep -q "does not match" "$o/err.other" && ok "m68k_bridge: a stub with the other table's hash exits 70" || bad "m68k_bridge: other hash: status $st, $(head -c 200 "$o/err.other")"
}

leg_ppc() {
	local P="${PPC_PREFIX:-$HOME/src/darling/build-macos/toolchain/prefix}" o="$D/ppc" core
	local T="$P/bin/powerpc-apple-darwin8" PG="$ROOT/tests/mldr/macos/ppcguest"
	require_host_arch arm64 "the ppc engine of ppcg_host runs on Apple silicon only"
	local PZ; PZ="$(printf '0x%x' $((4 * 4096)))" # the guest executable's first page, as ppcg_host maps it
	FMT_DIR="${FMT_DIR:-$(brew --prefix fmt 2> /dev/null)/lib}" # libfmt, which the Dolphin objects need
	[ -f "${PPC_LIBS:-/nonexistent}/libdolphin-ppc.a" ] || { echo "FAIL: PPC_LIBS must name a directory with libdolphin-ppc.a and darwin_ppc.cpp.o"; exit 2; }
	for t in gcc as ld; do need_tool "$T-$t" "PPC_PREFIX, the cctools-port toolchain"; done
	mkdir -p "$o"

	python3 -I "$MH/hostlib/hostlib-stubgen.py" ppc "$DUMP" > "$o/stub.s"
	"$T-as" -arch ppc -o "$o/stub.o" "$o/stub.s"
	"$T-ld" -arch ppc -dylib -macosx_version_min 10.5 -install_name /usr/lib/libtrivial.dylib -o "$o/libtrivial.dylib" "$o/stub.o"
	"$T-gcc" -O2 -fPIC -fno-common -fno-stack-protector -ffreestanding -fno-builtin -nostdinc -Wall -Wextra -Werror \
		-DHG_ARCH_H='"hostlib_guest_ppc.h"' -I"$HERE" -c -o "$o/guest.o" "$HERE/hostlib_guest.c"
	"$T-as" -arch ppc -o "$o/crt.o" "$PG/crt_ppc.s"
	"$T-ld" -arch ppc -macosx_version_min 10.5 -e start -pagezero_size "$PZ" -o "$o/guest" "$o/crt.o" "$o/guest.o" "$o/libtrivial.dylib"
	printf 'int main(void) { return 0; }\n' > "$o/notrap.c"
	"$T-gcc" -O2 -ffreestanding -fno-builtin -nostdinc -c -o "$o/notrap.o" "$o/notrap.c"
	"$T-ld" -arch ppc -macosx_version_min 10.5 -e start -pagezero_size "$PZ" -o "$o/notrap" "$o/crt.o" "$o/notrap.o"
	ppc_build_host "$o/bridge"
	ppc_build_host "$o/plain" "" ""
	ppc_build_host "$o/gone" "-Dth_add=th_gone_away"
	local H="$o/bridge/ppcg_host" dl="--dylib /usr/lib/libtrivial.dylib=$o/libtrivial.dylib"

	{ cat "$GOLDEN"; printf '%s\n' "$PPC_EXTRAS"; } > "$o/want.txt"
	for core in ${CORES:-interpreter cached jit}; do
		local st=0
		DARLING_PPC_CORE=$core bound "$H" $dl "$o/guest" > "$o/out.$core" 2> "$o/err.$core" || st=$?
		if [ "$st" = 0 ] && cmp -s "$o/out.$core" "$o/want.txt"; then ok "ppc $core: output equals the native golden and the bridge-only cases"
		else bad "ppc $core: status $st; $(errwhy "$o/err.$core"); diff against the wanted output: $(diff "$o/want.txt" "$o/out.$core" | head -6 | tr '\n' '|')"; fi
		grep -q "guest_syscalls=$PPC_SYSCALLS\$" "$o/err.$core" && ok "ppc $core: guest_syscalls=$PPC_SYSCALLS (35 traps and calls, a write and the exit)" \
			|| bad "ppc $core: guest_syscalls is not $PPC_SYSCALLS: $(grep guest_syscalls "$o/err.$core")"
	done

	# a stub whose hash datum was patched is refused at load, exit 70
	python3 -I - "$o/libtrivial.dylib" "$o/libtrivial_patched.dylib" "$(head -1 "$DUMP" | cut -d' ' -f2)" <<'PY'
import sys
d = open(sys.argv[1], "rb").read()
h = bytes.fromhex(sys.argv[3])
assert d.count(h) == 1, "the hash datum must be in the stub once"
open(sys.argv[2], "wb").write(d.replace(h, h[:-1] + bytes([h[-1] ^ 1])))
PY
	local st=0
	bound "$H" --dylib /usr/lib/libtrivial.dylib="$o/libtrivial_patched.dylib" "$o/guest" > /dev/null 2> "$o/err.patched" || st=$?
	[ "$st" = 70 ] && grep -q "does not match" "$o/err.patched" && ok "ppc: a stub with a patched hash exits 70 with the reason" \
		|| bad "ppc: patched hash: status $st, $(head -c 200 "$o/err.patched")"

	# a provider without th_add: the open names it, exit 70
	st=0
	bound "$o/gone/ppcg_host" $dl "$o/guest" > /dev/null 2> "$o/err.gone" || st=$?
	[ "$st" = 70 ] && grep -q "th_add" "$o/err.gone" && ok "ppc: a provider missing th_add exits 70 and names it" \
		|| bad "ppc: missing provider function: status $st, $(head -c 200 "$o/err.gone")"

	# a host built without the flag: a guest that traps dies on the unknown number, one that does not trap is unaffected
	st=0
	bound "$o/plain/ppcg_host" $dl "$o/guest" > /dev/null 2> "$o/err.plain" || st=$?
	[ "$st" = 70 ] && grep -q "unsupported guest syscall 1145233408 " "$o/err.plain" && ok "ppc: a host without the flag dies on the bridge number" \
		|| bad "ppc: host without the flag: status $st, $(head -c 200 "$o/err.plain")"
	# The table's numbers are the bridge's only once a library with the table's install name and its hash is loaded. Without
	# that, a raw trap is the death of an unsupported number, a library under the install name needs a hash, and a stub of the
	# table anywhere else (the main program) is refused: none of them is a call that nobody checked.
	printf 'int main(void) { register long r0 __asm__("r0") = 0x4442e000; __asm__ volatile("sc\\n\\tnop" : : "r"(r0) : "memory"); return 0; }\n' > "$o/rawtrap.c"
	"$T-gcc" -O2 -ffreestanding -fno-builtin -nostdinc -c -o "$o/rawtrap.o" "$o/rawtrap.c"
	"$T-ld" -arch ppc -macosx_version_min 10.5 -e start -pagezero_size "$PZ" -o "$o/rawtrap" "$o/crt.o" "$o/rawtrap.o"
	st=0
	bound "$H" "$o/rawtrap" > /dev/null 2> "$o/err.raw" || st=$?
	[ "$st" = 70 ] && grep -q "unsupported guest syscall 1145233408 " "$o/err.raw" && ok "ppc: a raw bridge number before any stub was verified dies as an unsupported number" \
		|| bad "ppc: raw bridge number: status $st, $(head -c 200 "$o/err.raw")"
	printf 'int main(void) { register long r0 __asm__("r0") = 0x44423000; __asm__ volatile("sc\\n\\tnop" : : "r"(r0) : "memory"); return 0; }\n' > "$o/rawtrap3.c"
	"$T-gcc" -O2 -ffreestanding -fno-builtin -nostdinc -c -o "$o/rawtrap3.o" "$o/rawtrap3.c"
	"$T-ld" -arch ppc -macosx_version_min 10.5 -e start -pagezero_size "$PZ" -o "$o/rawtrap3" "$o/crt.o" "$o/rawtrap3.o"
	st=0
	bound "$H" "$o/rawtrap3" > /dev/null 2> "$o/err.raw3" || st=$?
	[ "$st" = 70 ] && grep -q "unsupported guest syscall 1145188352 " "$o/err.raw3" && ok "ppc: a raw number of a library no table is for, with nothing verified, dies too" \
		|| bad "ppc: raw number of no table before any stub was verified: status $st, $(errwhy "$o/err.raw3")"
	sed '/^\t\.data/,$d' "$o/stub.s" > "$o/stub_nohash.s"
	"$T-as" -arch ppc -o "$o/stub_nohash.o" "$o/stub_nohash.s"
	"$T-ld" -arch ppc -dylib -macosx_version_min 10.5 -install_name /usr/lib/libtrivial.dylib -o "$o/libtrivial_nohash.dylib" "$o/stub_nohash.o"
	st=0
	bound "$H" --dylib /usr/lib/libtrivial.dylib="$o/libtrivial_nohash.dylib" "$o/guest" > /dev/null 2> "$o/err.nohash" || st=$?
	[ "$st" = 70 ] && grep -q "install name and no hash" "$o/err.nohash" && ok "ppc: a library under the table's install name without a hash exits 70" \
		|| bad "ppc: library without a hash: status $st, $(head -c 200 "$o/err.nohash")"
	"$T-ld" -arch ppc -dylib -macosx_version_min 10.5 -install_name /usr/lib/libother.dylib -o "$o/libother.dylib" "$o/stub.o"
	"$T-ld" -arch ppc -macosx_version_min 10.5 -e start -pagezero_size "$PZ" -o "$o/guest_other" "$o/crt.o" "$o/guest.o" "$o/libother.dylib"
	st=0
	bound "$H" --dylib /usr/lib/libother.dylib="$o/libother.dylib" "$o/guest_other" > /dev/null 2> "$o/err.other" || st=$?
	[ "$st" = 70 ] && grep -q "outside a library of its install name" "$o/err.other" && ok "ppc: the table's stub under another install name exits 70" \
		|| bad "ppc: the table's stub under another name: status $st, $(head -c 200 "$o/err.other")"
	{ printf '\t.data\n\t.globl\t___dh_abi_hash\n___dh_abi_hash:\n\t.byte\t'; head -1 "$DUMP" | cut -d' ' -f2 | sed 's/\(..\)/0x\1, /g; s/, $//'; } > "$o/main_hash.s"
	"$T-as" -arch ppc -o "$o/main_hash.o" "$o/main_hash.s"
	"$T-ld" -arch ppc -macosx_version_min 10.5 -e start -pagezero_size "$PZ" -o "$o/guest_own" "$o/crt.o" "$o/guest.o" "$o/main_hash.o" "$o/libtrivial.dylib"
	python3 -I - "$o/main_hash.s" "$o/main_other.s" <<'PY' # the last byte of the hash is another
import re, sys
t = open(sys.argv[1]).read()
m = list(re.finditer(r"0x([0-9a-f]{2})(?!.*0x)", t, re.S))[-1]
open(sys.argv[2], "w").write(t[:m.start(1)] + "%02x" % (int(m.group(1), 16) ^ 1) + t[m.end(1):])
PY
	"$T-as" -arch ppc -o "$o/main_other.o" "$o/main_other.s"
	"$T-ld" -arch ppc -macosx_version_min 10.5 -e start -pagezero_size "$PZ" -o "$o/guest_otherhash" "$o/crt.o" "$o/guest.o" "$o/main_other.o" "$o/libtrivial.dylib"
	# with the library verified and a call made, the number 64 KiB above the range is still an unsupported syscall and not a
	# bridge number, and so is the one below it: the hook ends where the range ends
	# The same with the numbers of the other table, which this guest did not verify (the m68k_bridge table has its own bit), and
	# with the raw trap of a library no table is for while nothing is verified: all of them end the run.
	for nr in 0x44430000 0x4441ffff 0x44421000; do
		printf 'extern int th_add(int, int, int *); static int (*volatile f)(int, int, int *) = th_add; int main(void) { int o; f(1, 2, &o); register long r0 __asm__("r0") = %s; __asm__ volatile("sc\\n\\tnop" : : "r"(r0) : "memory"); return 0; }\n' "$nr" > "$o/tail.c"
		"$T-gcc" -O2 -fPIC -ffreestanding -fno-builtin -nostdinc -c -o "$o/tail.o" "$o/tail.c"
		"$T-ld" -arch ppc -macosx_version_min 10.5 -e start -pagezero_size "$PZ" -o "$o/tail" "$o/crt.o" "$o/tail.o" "$o/libtrivial.dylib"
		st=0
		bound "$H" $dl "$o/tail" > /dev/null 2> "$o/err.tail" || st=$?
		[ "$st" = 70 ] && grep -q "unsupported guest syscall $((nr)) " "$o/err.tail" && ok "ppc: $nr is no bridge number of this guest (exit 70)" \
			|| bad "ppc: $nr after a verified library: status $st, $(errwhy "$o/err.tail")"
	done
	st=0
	bound "$H" $dl "$o/guest_otherhash" > /dev/null 2> "$o/err.otherhash" || st=$?
	[ "$st" = 70 ] && grep -q "outside a library of its install name" "$o/err.otherhash" && ok "ppc: a main program that carries another table's hash exits 70 too" \
		|| bad "ppc: main program with another hash: status $st, $(head -c 200 "$o/err.otherhash")"
	st=0
	bound "$H" $dl "$o/guest_own" > /dev/null 2> "$o/err.own" || st=$?
	[ "$st" = 70 ] && grep -q "outside a library of its install name" "$o/err.own" && ok "ppc: a main program that carries the table's hash exits 70, with the real library loaded too" \
		|| bad "ppc: main program with the table's hash: status $st, $(head -c 200 "$o/err.own")"
	leg_ppc_m68k "$H" "$T" "$PZ"
	st=0
	bound "$o/plain/ppcg_host" "$o/notrap" > /dev/null 2> "$o/err.notrap" || st=$?
	[ "$st" = 0 ] && ok "ppc: a host without the flag runs a guest that does not trap" || bad "ppc: notrap guest on the plain host: status $st"
}
