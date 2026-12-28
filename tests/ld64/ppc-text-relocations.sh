# Copyright (C) 2026 Lubos Dolezel
# Host test for PowerPC instruction relocations in slidable dylibs.
# Usage: ppc-text-relocations.sh <ld64 binary> <PowerPC assembler>

set -eu

ld=$1
assembler=$2
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

assemble() {
	force=$1
	source=$2
	output=$3
	if [ "$force" = yes ]; then
		"$assembler" -arch ppc -force_cpusubtype_ALL -o "$output" "$source"
	else
		"$assembler" -arch ppc -o "$output" "$source"
	fi
}

assemble yes "$here/ppc-text-relocations.s" "$tmp/cases.o"
assemble no "$here/ppc-text-relocations-targets.s" "$tmp/targets.o"
assemble no "$here/ppc-text-relocations-pic.s" "$tmp/pic.o"
assemble no "$here/ppc-text-relocations-control.s" "$tmp/control.o"
assemble no "$here/ppc-text-relocations-stub.s" "$tmp/stub.o"
assemble no "$here/ppc-text-relocations-stub-target.s" "$tmp/stub-target.o"
assemble no "$here/ppc-text-relocations-absolute-branch.s" "$tmp/absolute-branch.o"

"$ld" -arch ppc -dylib -macosx_version_min 10.5 -seg1addr 0x10000 \
	-read_only_relocs suppress -no_uuid -o "$tmp/suppress.dylib" "$tmp/cases.o" "$tmp/targets.o" 2>"$tmp/suppress.err"
python3 -I "$here/ppc-text-relocations.py" "$tmp/suppress.dylib"

if "$ld" -arch ppc -dylib -macosx_version_min 10.5 -seg1addr 0x10000 -no_uuid \
	-o "$tmp/error.dylib" "$tmp/cases.o" "$tmp/targets.o" >"$tmp/error.out" 2>&1; then
	echo "FAIL: non-PIC dylib linked without -read_only_relocs suppress or warning"
	exit 1
fi
if ! grep -q "illegal text-relocation" "$tmp/error.out"; then
	echo "FAIL: non-PIC dylib failed for an unexpected reason"
	sed -n '1,20p' "$tmp/error.out"
	exit 1
fi
echo "PASS: default read-only relocation policy still rejects the dylib"

"$ld" -arch ppc -dylib -macosx_version_min 10.5 -seg1addr 0x10000 \
	-read_only_relocs warning -no_uuid -o "$tmp/warning.dylib" "$tmp/cases.o" "$tmp/targets.o" 2>"$tmp/warning.err"
if ! grep -q "text reloc" "$tmp/warning.err"; then
	echo "FAIL: -read_only_relocs warning did not warn"
	exit 1
fi
python3 -I "$here/ppc-text-relocations.py" "$tmp/warning.dylib"

"$ld" -arch ppc -dylib -macosx_version_min 10.5 -seg1addr 0x10000 -no_uuid \
	-o "$tmp/pic.dylib" "$tmp/pic.o" 2>"$tmp/pic.err"
python3 -I "$here/ppc-text-relocations.py" --empty "$tmp/pic.dylib"

"$ld" -arch ppc -macosx_version_min 10.5 -e _main_entry -no_uuid \
	-o "$tmp/main" "$tmp/cases.o" "$tmp/targets.o" 2>"$tmp/main.err"
python3 -I "$here/ppc-text-relocations.py" --empty "$tmp/main"

"$ld" -arch ppc -dylib -macosx_version_min 10.5 -seg1addr 0x10000 \
	-read_only_relocs suppress -no_uuid -o "$tmp/control.dylib" "$tmp/control.o" "$tmp/targets.o" 2>"$tmp/control.err"
python3 -I "$here/ppc-text-relocations.py" --flags-like "$tmp/suppress.dylib" "$tmp/control.dylib"

"$ld" -arch ppc -dylib -macosx_version_min 10.5 -install_name /tmp/libstub-target.dylib \
	-no_uuid -o "$tmp/stub-target.dylib" "$tmp/stub-target.o" 2>"$tmp/stub-target.err"
"$ld" -arch ppc -dylib -macosx_version_min 10.5 -read_only_relocs suppress -no_uuid \
	-o "$tmp/stub.dylib" "$tmp/stub.o" "$tmp/stub-target.dylib" 2>"$tmp/stub.out"
python3 -I "$here/ppc-text-relocations.py" --stub "$tmp/stub.dylib"

"$ld" -arch ppc -dylib -macosx_version_min 10.5 -seg1addr 0x10000 \
	-read_only_relocs suppress -no_uuid -o "$tmp/absolute-branch.dylib" \
	"$tmp/absolute-branch.o" "$tmp/targets.o" 2>"$tmp/absolute-branch.out"
python3 -I "$here/ppc-text-relocations.py" --absolute-branch "$tmp/absolute-branch.dylib"
