#!/bin/bash
# build.sh SRC_DIR OUT_DIR [arm64|x86_64|i386]: builds OUT_DIR/libSystem.B.dylib. i386 links with the cctools-port ld64 named by LD64
# (no stand-in, no signature: Apple tools cannot sign i386). For arm64 and x86_64, ld64 needs every dylib to link some
# libSystem*.dylib, so we link a stand-in .tbd and strip_dep.py removes that load command.
set -euo pipefail
SRC="$1"; OUT="$2"; ARCH="${3:-arm64}"
case "$ARCH" in arm64) ASM=libsystem.s ;; x86_64) ASM=libsystem_x86_64.s ;;
	i386) ASM=libsystem_i386.s ;; *) echo "build.sh: bad arch $ARCH" >&2; exit 2 ;; esac
mkdir -p "$OUT/stub"
if [ "$ARCH" = i386 ]; then
	: "${LD64:?LD64 must name the cctools-port ld64 (tests/mldr/macos/probes/toolchain/run.sh builds it)}"
	clang -target i386-apple-macos10.6 -c "$SRC/$ASM" -o "$OUT/libsystem_i386.o"
	"$LD64" -arch i386 -dylib -macosx_version_min 10.6 -install_name /usr/lib/libSystem.B.dylib -o "$OUT/libSystem.B.dylib" "$OUT/libsystem_i386.o"
	exit 0
fi
cat > "$OUT/stub/libSystem.tbd" <<TBD
--- !tapi-tbd
tbd-version:     4
targets:         [ $ARCH-macos ]
install-name:    '/usr/lib/libSystem.dylib'
current-version: 1
exports:
  - targets:         [ $ARCH-macos ]
    symbols:         [ dyld_stub_binder ]
...
TBD
# arm64 also carries the dyld-facing C half. It links with sdk 10.13 because dyld refuses a __dyld section in an image
# built against sdk 10.14 or later unless it is libdyld itself. -init_offsets keeps the image free of rebase opcodes.
EXTRA=(); LF=(); TGT=(-arch "$ARCH")
if [ "$ARCH" = arm64 ]; then
	clang -target arm64-apple-macos11 -O1 -ffreestanding -fno-builtin -fno-stack-protector -c "$SRC/libsystem_dyld.c" -o "$OUT/libsystem_dyld.o"
	EXTRA=("$OUT/libsystem_dyld.o"); LF=(-Wl,-platform_version,macos,11.0,10.13 -Wl,-init_offsets); TGT=(-target arm64-apple-macos11)
fi
clang "${TGT[@]}" -dynamiclib -nostdlib -Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache ${LF[@]+"${LF[@]}"} \
	-install_name /usr/lib/libSystem.B.dylib -L"$OUT/stub" -lSystem "$SRC/$ASM" ${EXTRA[@]+"${EXTRA[@]}"} -o "$OUT/libSystem.B.dylib"
python3 -I "$SRC/strip_dep.py" "$OUT/libSystem.B.dylib" /usr/lib/libSystem.dylib
codesign -s - -f "$OUT/libSystem.B.dylib" 2> /dev/null
