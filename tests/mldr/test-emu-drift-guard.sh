#!/usr/bin/env bash
# Tests the drift guard at the end of tests/mldr/run-emu-unit-tests.sh. The real script runs against
# scratch copies of the CMake files with a stand-in compiler, so no emulator sources, FEX or aarch64
# host are needed. The unchanged files must pass; each variant must fail with the stated message.
#
#   tests/mldr/test-emu-drift-guard.sh
set -u

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
failed=0

# stand-ins: the compiler writes a program that succeeds, uname reports aarch64
mkdir -p "$scratch/bin"
cat > "$scratch/bin/fake-cc" <<'STUB'
#!/bin/sh
while [ $# -gt 0 ]; do
	if [ "$1" = -o ]; then printf '#!/bin/sh\nexit 0\n' > "$2" && chmod +x "$2"; fi
	shift
done
STUB
printf '#!/bin/sh\necho aarch64\n' > "$scratch/bin/uname"
chmod +x "$scratch/bin/fake-cc" "$scratch/bin/uname"

# fresh NAME: a scratch tree laid out like the repository
fresh() {
	t=$scratch/$1
	mkdir -p "$t/tests/mldr" "$t/tests/launcher" "$t/src/startup/mldr" "$t/src/include"
	cp "$root/tests/mldr/run-emu-unit-tests.sh" "$t/tests/mldr/"
	cp "$root/src/startup/CMakeLists.txt" "$t/src/startup/"
	cp "$root/src/startup/mldr/CMakeLists.txt" "$t/src/startup/mldr/"
	cp "$root/src/include/darling-config.h.in" "$t/src/include/"
	for helper in emu-x11-layout-probe.sh test-build-fexcore-shim.sh; do
		printf '#!/bin/sh\nexit 0\n' > "$t/tests/mldr/$helper"
		chmod +x "$t/tests/mldr/$helper"
	done
	printf 'import sys\nsys.exit(0)\n' > "$t/tests/launcher/shell-loop.py"
	printf '#!/bin/sh\nexit 0\n' > "$t/tests/launcher/extract-fallback.sh"
	chmod +x "$t/tests/launcher/extract-fallback.sh"
}

# check NAME STATUS MESSAGE: runs the scratch copy of NAME and compares
check() {
	local out status
	out=$(env -u DOLPHIN_PPC_DIR -u FEXCORE_SOURCE_DIR -u EMU_BACKEND_LIB -u EMU_REQUIRE_GUEST PATH="$scratch/bin:$PATH" \
		CC="$scratch/bin/fake-cc" CXX="$scratch/bin/fake-cc" "$scratch/$1/tests/mldr/run-emu-unit-tests.sh" 2>&1)
	status=$?
	if [ "$status" = "$2" ] && grep -qF -- "$3" <<< "$out"; then
		echo "ok $1"
	else
		tail -20 <<< "$out"
		echo "FAIL $1: exit status $status, expected $2 and \"$3\""
		failed=1
	fi
}

# append NAME LINE...: adds lines to the scratch mldr CMake file of NAME
append() {
	local name=$1
	shift
	printf '%s\n' "$@" >> "$scratch/$name/src/startup/mldr/CMakeLists.txt"
}

fresh unchanged
check unchanged 0 "tests passed"

fresh compound_condition
append compound_condition 'if (DARLING_EMU_GUESTS AND NOT DARLING_EMU_COMPAT32)' \
	'	add_test(NAME mldr_emu_fake COMMAND mldr_emu_fake_test)' 'endif()'
check compound_condition 1 "ctest mldr_emu_fake is registered"

fresh other_condition
append other_condition 'if (SOME_LATER_OPTION)' '	add_test(NAME mldr_later COMMAND mldr_later_test)' 'endif()'
check other_condition 1 "ctest mldr_later is registered"

fresh split_name
append split_name 'add_test(' '	NAME mldr_split COMMAND mldr_split_test)'
check split_name 1 "ctest unparsed-add_test-at-line-"

fresh stale_exclusion
sed -i '/add_test(NAME mldr_fat_slice /d' "$scratch/stale_exclusion/src/startup/mldr/CMakeLists.txt"
check stale_exclusion 1 "mldr_fat_slice is listed here but not registered"

fresh suffixed_name
append suffixed_name 'add_test(NAME mldr_ppc_backend${sfx} COMMAND mldr_ppc_backend_test)'
check suffixed_name 1 'ctest mldr_ppc_backend${sfx} is registered'

fresh second_on_line
append second_on_line 'add_test(NAME mldr_fat_slice COMMAND a) add_test(NAME mldr_hidden COMMAND b)'
check second_on_line 1 "ctest unparsed-add_test-at-line-"

fresh stale_covered
sed -i '/add_test(NAME mldr_emu_abi32 /d' "$scratch/stale_covered/src/startup/mldr/CMakeLists.txt"
check stale_covered 1 "mldr_emu_abi32 is listed here but not registered"

fresh both_lists
sed -i '/^not_run_here=(/i covered_ctest+=(mldr_fat_slice)' "$scratch/both_lists/tests/mldr/run-emu-unit-tests.sh"
check both_lists 1 "mldr_fat_slice is listed both as run and in not_run_here"

exit $failed
