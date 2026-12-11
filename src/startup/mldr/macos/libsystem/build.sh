#!/bin/bash
# build.sh SRC_DIR OUT_DIR [arm64|x86_64]: builds OUT_DIR/libSystem.B.dylib. ld64 needs every dylib to link some
# libSystem*.dylib, so we link a stand-in .tbd and strip_dep.py removes that load command.
set -euo pipefail
SRC="$1"; OUT="$2"; ARCH="${3:-arm64}"
case "$ARCH" in arm64) ASM=libsystem.s ;; x86_64) ASM=libsystem_x86_64.s ;; *) echo "build.sh: bad arch $ARCH" >&2; exit 2 ;; esac
mkdir -p "$OUT/stub"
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
clang -arch "$ARCH" -dynamiclib -nostdlib -Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache \
	-install_name /usr/lib/libSystem.B.dylib -L"$OUT/stub" -lSystem "$SRC/$ASM" -o "$OUT/libSystem.B.dylib"
python3 -I "$SRC/strip_dep.py" "$OUT/libSystem.B.dylib" /usr/lib/libSystem.dylib
codesign -s - -f "$OUT/libSystem.B.dylib" 2> /dev/null
