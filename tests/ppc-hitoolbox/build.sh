#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds the Carbon tests of tests/src (HIToolbox: events, windows, menus, controls, the Classic Event Manager) for
# 32-bit PowerPC (Mac OS X 10.5; each records the 10.5 SDK, which the era-gated behavior of QuickDraw looks at), linked with the ppc slice of the Carbon umbrella, as ppc_<name> in the output
# directory: the same programs that run on the other slices. Not built here: carbon_cgevent_stream_bench (a time limit
# per event that the interpreter does not meet) and carbon_controls_picture (it reads the window back with
# CGWindowListCreateImage).
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
#
# Run them in the guest (DARLING_EMU_GUESTS has ppc) with a display, as the x86 builds of the same programs:
# `darling shell <output>/ppc_<name>` ends with a PASS line, or prints the failed checks.
set -e
B=$(realpath "$1")
T="$2/bin/powerpc-apple-darwin8"
OUT=$(realpath -m "$3")
ROOT=$(realpath "${4:-/usr/local/libexec/darling}")
HERE=$(dirname "$(realpath "$0")")
S=$(realpath "$HERE/../..")
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
mkdir -p "$OUT"
SDK=$S/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk
CF=$B/src/external/corefoundation/ppc-mirror/corefoundation
HELPERS=""
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS="$HELPERS $W/$f.o"
done
LD=$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld
F=$ROOT/System/Library/Frameworks
# Only the Carbon umbrella, as -framework Carbon links a program built against the 10.5 SDK: the program's imports
# name Carbon, and reach HIToolbox, ApplicationServices, CoreServices and CoreFoundation through its re-exports
LIBS="$F/Carbon.framework/Versions/A/Carbon"

TESTS="carbon_application_event_loop carbon_cgevent_stream carbon_command_focus_window carbon_controls carbon_dialog_first_selection
	carbon_event_additions carbon_event_legacy_names carbon_event_queue carbon_getkeys carbon_hotkeys carbon_hotkeys_stream
	carbon_key_events carbon_keyboard_constants carbon_menu_look carbon_menu_strip carbon_menus carbon_menus_gui carbon_menus_nib
	carbon_menus_same_id carbon_mouse_tracking_parameters carbon_param_text carbon_popup_quick_click carbon_standard_menus
	carbon_user_focus_window carbon_window_placement classic_event_manager classic_event_manager_menu_keys
	classic_event_windows classic_os_event_queue_thread qd_device_depth_old_sdk qd_pixmap_handle qd_screen_8bit qd_screen_framebuffer qd_animate_palette_batch qd_activate_palette qd_palette_update_events qd_window_oversize_context carbon_window_grow_icon_off_display
	carbon_window_move_onto_display"
# TESTS_ONLY="name ..." builds just those
for name in ${TESTS_ONLY:-$TESTS}; do
	"$T-gcc" -std=gnu99 -O1 -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc \
		-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
		-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
		-I"$CF/include" -I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
		-I"$S/framework-include" -c "$S/tests/src/$name.c" -o "$W/$name.o"
	"$LD" -arch ppc -macosx_version_min 10.5 -sdk_version 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_$name" \
		"$B/src/external/csu/ppc/crt1.10.5.o" "$W/$name.o" $HELPERS $LIBS \
		-lSystem "$("$T-gcc" -print-libgcc-file-name)"
done
