#!/bin/bash
# build.sh SRC_DIR OUT_DIR: builds OUT_DIR/libSystem.B.dylib. ld64 needs every dylib to link some
# libSystem*.dylib, so we link a stand-in .tbd and strip_dep.py removes that load command.
set -euo pipefail
SRC="$1"; OUT="$2"
mkdir -p "$OUT/stub"
cat > "$OUT/stub/libSystem.tbd" <<'TBD'
--- !tapi-tbd
tbd-version:     4
targets:         [ arm64-macos ]
install-name:    '/usr/lib/libSystem.dylib'
current-version: 1
exports:
  - targets:         [ arm64-macos ]
    symbols:         [ dyld_stub_binder ]
...
TBD
clang -arch arm64 -dynamiclib -nostdlib -Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache \
	-install_name /usr/lib/libSystem.B.dylib -L"$OUT/stub" -lSystem "$SRC/libsystem.s" -o "$OUT/libSystem.B.dylib"
python3 -I "$SRC/strip_dep.py" "$OUT/libSystem.B.dylib" /usr/lib/libSystem.dylib
codesign -s - -f "$OUT/libSystem.B.dylib" 2> /dev/null
