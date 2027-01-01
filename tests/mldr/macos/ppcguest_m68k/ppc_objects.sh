#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The proof (proof.c, proof_ppc.c) and the code it runs on (cfm_m68k.c, cfm_m68k_stub.c) as PowerPC objects, read only with the
# toolchain at PPC_PREFIX (default $ROOT/build-macos/toolchain/prefix): each must compile with -Werror, and the names that the set
# leaves undefined, sorted by where each comes from, and the libSystem ones are compared with what the private libSystem
# exports (src/startup/mldr/macos/libsystem/libSystem.tbd). Prints the names the guest needs that it does not export, and fails if
# they are not exactly EXPECT_MISSING (time localtime_r). The complete link set is printed: libSystem names, the bridge's calls, the compiler's
# saves, and the one name (cfm_bridge_call, cfm_bridge.c) that a file not compiled here must supply; any other name fails. The headers are tests/mldr/ppc_check/*.h, hand-written, not the SDK's:
# this shows that the set compiles for the guest's ABI and what it imports, not that it links.
# OUT=dir for the objects (default the current directory). Exit 77: no compiler.
set -u
export LC_ALL=C
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../../.." && pwd)
PPC_PREFIX=${PPC_PREFIX:-$ROOT/build-macos/toolchain/prefix}
OUT=${OUT:-$PWD}
GCC=$PPC_PREFIX/bin/powerpc-apple-darwin8-gcc
NM=$PPC_PREFIX/bin/powerpc-apple-darwin8-nm
EXPECT_MISSING=${EXPECT_MISSING:-"_localtime_r _time"}
if [ ! -x "$GCC" ] || [ ! -x "$NM" ]; then
	echo "SKIPPED: ppc_objects, no PowerPC compiler at $PPC_PREFIX (set PPC_PREFIX)"
	exit 77
fi
L=$ROOT/src/frameworks/Carbon/LaunchCFMApp
M=$ROOT/src/startup/mldr/emu/m68k
# the alignment the bridged build asks of the region: one place, the CMake variable of the emu/m68k project
ALIGN=${CFM_HOST_ALIGN:-$(sed -n 's/^.*set(CFM_HOST_ALIGN \([^)]*\)).*/\1/p' "$M/CMakeLists.txt")}
[ -n "$ALIGN" ] || { echo "FAIL: no CFM_HOST_ALIGN"; exit 1; }
TBD=$ROOT/src/startup/mldr/macos/libsystem/libSystem.tbd
mkdir -p "$OUT"
objs=()
for src in "$HERE/proof.c" "$HERE/proof_ppc.c" "$L/cfm_m68k.c" "$L/cfm_m68k_marshal.c" "$L/cfm_m68k_stub.c"; do
	o="$OUT/$(basename "$src" .c)_ppc.o"
	"$GCC" -std=gnu11 -ffreestanding -O2 -Wall -Wextra -Werror -DCFM_M68K_REGION_ALIGN=$ALIGN \
		-I"$ROOT/tests/mldr/ppc_check" -I"$HERE" -I"$L" -I"$M" -I"$M/macos" -I"$ROOT/src/frameworks/Carbon/Classic" \
		-c "$src" -o "$o" || { echo "FAIL: $(basename "$src") does not compile for PowerPC"; exit 1; }
	objs+=("$o")
done
undef=$("$NM" -u "${objs[@]}" 2> /dev/null | grep -v ':$' | tr -d ' ' | sort -u)
defined=$("$NM" -g "${objs[@]}" 2> /dev/null | awk '$2 ~ /[TDBS]/ { print $3 }' | sort -u)
need=$(comm -23 <(printf '%s\n' "$undef") <(printf '%s\n' "$defined") | grep -v '^$')
# The complete link set, by where each undefined name comes from. Anything outside these lists fails.
# - the compiler: the out-of-line register saves of libgcc
# - the bridge: the provider calls of the wrapper (the flat header's prototypes), which the table of the bridge supplies
# - other files of LaunchCFMApp that are not compiled here (they need the system headers the fake ones do not have): named with the file
# - libSystem: everything else, compared with the private libSystem's export list
compiler=$(printf '%s\n' "$need" | grep -E '^(saveGPR|restGPR)' | tr '\n' ' ')
bridge=$(printf '%s\n' "$need" | grep -E '^_m68kb_' | tr '\n' ' ')
others=$(printf '%s\n' "$need" | grep -E '^_cfm_|^_classic_' | tr '\n' ' ')
system=$(printf '%s\n' "$need" | grep -Ev '^(saveGPR|restGPR|_m68kb_|_cfm_|_classic_)')
# Every set is exact: a name that is new fails, in libSystem (exported or not) and in the bridge (_m68kb_), so that a new dependency is a decision
# of the one who adds it, with this list changed in the same commit.
EXPECT_SYSTEM=${EXPECT_SYSTEM:-"___stderrp _close _exit _fprintf _free _getenv _localtime_r _malloc _memcpy _memset _mmap _mprotect _munmap _pipe _read _realloc _snprintf _strcmp _strlen _strtoul _time _write"}
EXPECT_BRIDGE=${EXPECT_BRIDGE:-"_m68kb_create _m68kb_destroy _m68kb_fault_address _m68kb_run _m68kb_set_address_bits _m68kb_set_stub _m68kb_set_time_zone _m68kb_trace_enabled _m68kb_trace_set_lowmem_map _m68kb_trace_set_traps"}
EXPECT_OTHERS=${EXPECT_OTHERS:-"_cfm_bridge_call"}  # cfm_bridge.c: calls a bridge routine of the guest, from the Mixed Mode side
exports=$(python3 -I - "$TBD" << 'PY'
import re, sys
t = open(sys.argv[1]).read()
print("\n".join(sorted(set(re.findall(r"[A-Za-z_][A-Za-z0-9_$.]*", t[t.index("symbols:"):])))))
PY
)
missing=$(comm -23 <(printf '%s\n' "$system") <(printf '%s\n' "$exports") | tr '\n' ' ' | sed 's/ $//')
echo "libSystem names needed: $(printf '%s ' $system)"
echo "  not exported by the private libSystem: $missing"
echo "bridge calls ($(printf '%s\n' $bridge | wc -l | tr -d ' ')): $bridge"
echo "compiler: $compiler"
echo "other files of LaunchCFMApp, not compiled here: $others"
want=$(printf '%s\n' $EXPECT_MISSING | sort | tr '\n' ' ' | sed 's/ $//')
want_others=$(printf '%s\n' $EXPECT_OTHERS | sort | tr '\n' ' ' | sed 's/ $//')
got_others=$(printf '%s\n' $others | sort | tr '\n' ' ' | sed 's/ $//')
same() { # same NAME WANT GOT: the two lists are the same set; the names only in one are said
	local w g
	w=$(printf '%s\n' $2 | sort -u); g=$(printf '%s\n' $3 | sort -u)
	[ "$w" = "$g" ] && return 0
	echo "FAIL: the $1 names are not the expected ones; new: $(comm -13 <(printf '%s\n' "$w") <(printf '%s\n' "$g") | tr '\n' ' ') gone: $(comm -23 <(printf '%s\n' "$w") <(printf '%s\n' "$g") | tr '\n' ' ')"
	return 1
}
same "libSystem" "$EXPECT_SYSTEM" "$system" || exit 1
same "bridge (_m68kb_)" "$EXPECT_BRIDGE" "$bridge" || exit 1
[ "$missing" = "$want" ] || { echo "FAIL: the names missing from the private libSystem are not the expected ones ($want)"; exit 1; }
[ "$got_others" = "$want_others" ] || { echo "FAIL: the names that other files must supply are not the expected ones ($want_others)"; exit 1; }
echo "PASS ppc_objects"
