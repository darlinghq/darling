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
	MUSL="${MUSL:-$(cd "$SRC/../../../../.." && pwd)/build-macos/musl}"
	[ "${MUSL_UNPINNED:-0}" = 1 ] || "$SRC/libc/fetch.sh" "$MUSL"
	"$SRC/libc/build_libc.sh" "$MUSL" "$OUT" i386 > /dev/null
	clang -target i386-apple-macos10.6 -O2 -ffreestanding -fno-builtin -fno-stack-protector -c "$SRC/libsystem_malloc.c" -o "$OUT/libsystem_malloc.o"
	clang -target i386-apple-macos10.6 -O2 -ffreestanding -fno-builtin -fno-stack-protector -c "$SRC/libsystem_st.c" -o "$OUT/libsystem_st.o"
	clang -target i386-apple-macos10.6 -c "$SRC/$ASM" -o "$OUT/libsystem_i386.o"
	clang -target i386-apple-macos10.6 -c "$SRC/libc/glue/setjmp_i386.s" -o "$OUT/setjmp_i386.o"
	python3 -I "$SRC/tbd_symbols.py" "$SRC/libSystem_i386.tbd" > "$OUT/exports.txt"
	printf 'dyld_stub_binder\n' >> "$OUT/exports.txt"
	"$LD64" -arch i386 -dylib -macosx_version_min 10.6 -install_name /usr/lib/libSystem.B.dylib \
		-exported_symbols_list "$OUT/exports.txt" -o "$OUT/libSystem.B.dylib" \
		"$OUT/libsystem_i386.o" "$OUT/libsystem_malloc.o" "$OUT/libsystem_st.o" "$OUT/setjmp_i386.o" $(cat "$OUT/libc/gen/objs.txt")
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
	# The C library is musl (MIT), fetched at a pinned commit and built with our glue (libc/). MUSL names the fetched tree.
	MUSL="${MUSL:-$(cd "$SRC/../../../../.." && pwd)/build-macos/musl}"
	# MUSL_UNPINNED=1 skips the pin check: only the mutation probes use it, on a copy they changed on purpose
	[ "${MUSL_UNPINNED:-0}" = 1 ] || "$SRC/libc/fetch.sh" "$MUSL"
	# Time zones come from Darling's Libc at a pinned commit (darling_dir.sh says where).
	. "$SRC/libc/darling_dir.sh"
	DARLING_LIBC="$(darling_dir "$MUSL" "$SRC/../../../../..")"; export DARLING_LIBC
	"$SRC/libc/fetch_darling.sh" "$DARLING_LIBC"
	"$SRC/libc/build_libc.sh" "$MUSL" "$OUT" > /dev/null
	for c in libsystem_dyld libsystem_vchroot libsystem_malloc libsystem_dl libsystem_tlv libsystem_mach libsystem_bootstrap libsystem_thread libsystem_lock libsystem_pthread libsystem_bsd; do
		clang -target arm64-apple-macos11 -O2 -ffreestanding -fno-builtin -fno-stack-protector -c "$SRC/$c.c" -o "$OUT/$c.o"
	done
	python3 -I "$SRC/tbd_symbols.py" "$SRC/libSystem.tbd" > "$OUT/exports.txt"
	# LS_TEST_HOOKS=1 also exports the names in test_hooks.txt, and writes a link stub that lists them to $OUT/libSystem.tbd; the shipped tbd never does
	if [ -n "${LS_TEST_HOOKS:-}" ]; then
		cat "$SRC/test_hooks.txt" >> "$OUT/exports.txt"
		sed "s/\[ dyld_stub_binder,/[ dyld_stub_binder, $(paste -sd, "$SRC/test_hooks.txt" | sed 's/,/, /g'),/" "$SRC/libSystem.tbd" > "$OUT/libSystem.tbd"
	fi
	EXTRA=("$OUT/libsystem_dyld.o" "$OUT/libsystem_vchroot.o" "$OUT/libsystem_malloc.o" "$OUT/libsystem_dl.o" "$OUT/libsystem_tlv.o" "$OUT/libsystem_mach.o" "$OUT/libsystem_bootstrap.o" "$OUT/libsystem_thread.o" "$OUT/libsystem_lock.o" "$OUT/libsystem_pthread.o" "$OUT/libsystem_bsd.o" "$SRC/libsystem_tlv.s" $(cat "$OUT/libc/gen/objs.txt") "$SRC/libc/glue/setjmp.s")
	LF=(-Wl,-platform_version,macos,11.0,10.13 -Wl,-init_offsets -Wl,-exported_symbols_list,"$OUT/exports.txt"); TGT=(-target arm64-apple-macos11)
elif [ "$ARCH" = x86_64 ]; then
	MUSL="${MUSL:-$(cd "$SRC/../../../../.." && pwd)/build-macos/musl}"
	[ "${MUSL_UNPINNED:-0}" = 1 ] || "$SRC/libc/fetch.sh" "$MUSL"
	"$SRC/libc/build_libc.sh" "$MUSL" "$OUT" x86_64 > /dev/null
	clang -target x86_64-apple-macos10.12 -O2 -ffreestanding -fno-builtin -fno-stack-protector -c "$SRC/libsystem_malloc.c" -o "$OUT/libsystem_malloc.o"
	clang -target x86_64-apple-macos10.12 -O2 -ffreestanding -fno-builtin -fno-stack-protector -c "$SRC/libsystem_st.c" -o "$OUT/libsystem_st.o"
	clang -target x86_64-apple-macos10.12 -c "$SRC/libc/glue/setjmp_x86_64.s" -o "$OUT/setjmp_x86_64.o"
	python3 -I "$SRC/tbd_symbols.py" "$SRC/libSystem_x86_64.tbd" > "$OUT/exports.txt"
	printf 'dyld_stub_binder\n' >> "$OUT/exports.txt"
	EXTRA=("$OUT/libsystem_malloc.o" "$OUT/libsystem_st.o" "$OUT/setjmp_x86_64.o" $(cat "$OUT/libc/gen/objs.txt"))
	LF=(-Wl,-platform_version,macos,10.12,10.13 -Wl,-exported_symbols_list,"$OUT/exports.txt"); TGT=(-target x86_64-apple-macos10.12)
fi
clang "${TGT[@]}" -dynamiclib -nostdlib -Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache ${LF[@]+"${LF[@]}"} \
	-install_name /usr/lib/libSystem.B.dylib -L"$OUT/stub" -lSystem "$SRC/$ASM" ${EXTRA[@]+"${EXTRA[@]}"} -o "$OUT/libSystem.B.dylib"
python3 -I "$SRC/strip_dep.py" "$OUT/libSystem.B.dylib" /usr/lib/libSystem.dylib
codesign -s - -f "$OUT/libSystem.B.dylib" 2> /dev/null
