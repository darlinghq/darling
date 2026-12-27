#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The list in dyld-port/launcher_imports.sh is exactly what launch.c imports, the check catches a new import, and no script has a
# second copy of the list. Env: OUT (build-macos/launcher_imports).
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
MLDR="$REPO/src/startup/mldr/macos"
. "$MLDR/host/host_arch.sh"
. "$MLDR/dyld-port/launcher_imports.sh"
OUT="${OUT:-$REPO/build-macos/launcher_imports}"; mkdir -p "$OUT"
die() { echo "FAIL launcher_imports: $1"; exit 1; }
CF=(-arch "$HOST_ARCH" -O2 -fno-stack-protector -ffreestanding -fno-builtin -I"$MLDR" -I"$REPO/src/startup/mldr")

clang "${CF[@]}" -c "$MLDR/dyld-port/launch.c" -o "$OUT/launch.o"
extra="$(launcher_extra_imports "$OUT/launch.o")" || die "cannot read launch.o"
[ -z "$extra" ] || die "launch.c imports names that are not in the list: $extra"
nm -uj "$OUT/launch.o" | sort > "$OUT/imports"
for name in $LAUNCHER_IMPORTS; do
	grep -qx "$name" "$OUT/imports" || die "$name is in the list, but launch.c does not import it"
done

# the check itself: a new import, and one that only starts like an allowed name, are reported; a missing object is an error
{ cat "$MLDR/dyld-port/launch.c"; echo 'extern int getpid(void), mach_msg_x(void); int planted(void) { return getpid() + mach_msg_x(); }'; } > "$OUT/planted.c"
clang "${CF[@]}" -I"$MLDR/dyld-port" -c "$OUT/planted.c" -o "$OUT/planted.o"
[ "$(launcher_extra_imports "$OUT/planted.o" | sort | tr '\n' ' ')" = "_getpid _mach_msg_x " ] || die "planted imports are not reported"
if launcher_extra_imports "$OUT/missing.o" > /dev/null 2>&1; then die "a missing object passes"; fi

# a script that deals with the launcher and holds many of the names has its own copy of the list
copies="$(cd "$REPO" && grep -rlE --include='*.sh' 'launch\.[co]' src/startup/mldr tests/mldr | grep -v '/launcher_imports\.sh$' |
	while IFS= read -r f; do
		n=0
		for name in $LAUNCHER_IMPORTS; do if grep -qw -- "$name" "$f"; then n=$((n + 1)); fi; done
		[ "$n" -lt 8 ] || echo "$f"
	done)"
[ -z "$copies" ] || die "own copy of the list in: $copies"
for script in src/startup/mldr/macos/dyld-port/run.sh tests/mldr/macos/mach_m3.sh tests/mldr/macos/mach_m4.sh; do
	grep -qE '^[^#]*IMPORTS="\$\(launcher_extra_imports "[^"]*/launch\.o"\)" && \[ -z "\$IMPORTS" \]' "$REPO/$script" || die "$script no longer checks launch.o"
done
echo "launcher_imports OK ($(wc -l < "$OUT/imports" | tr -d ' ') names imported)"
