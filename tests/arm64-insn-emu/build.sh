#!/bin/sh
# Builds the arm64 instruction emulation tests (darling-xnu, libsystem_kernel's arm64_insn_emu). Needs clang, a
# Mach-O linker for arm64 and the arm64 Darling SDK (pass CC, SDK, and LDFLAGS for the linker if needed).
#
# Run them in the guest, where each must print PASS each time:
#   ./insn-test; ./groups-test
#   DARLING_ARM64_INSN_EMU=trap ./insn-test   (emulated every time, code left as it is; the same for groups-test)
# On a host without FEAT_LRCPC, DARLING_ARM64_INSN_EMU=0 ./insn-test must die of SIGILL instead.
set -eu
cc=${CC:-clang}
sdk=${SDK:?set SDK to the arm64 Darling SDK}
# -mcpu=generic: the C part must not use the instructions under test; the .S files enable them themselves
"$cc" -target arm64-apple-macos11 -isysroot "$sdk" -mcpu=generic -O1 -Wall -Wextra ${LDFLAGS:-} \
	-o insn-test insn-test.c insn-cases.S
"$cc" -target arm64-apple-macos11 -isysroot "$sdk" -mcpu=generic -O1 -Wall -Wextra ${LDFLAGS:-} \
	-o groups-test groups-test.c groups-cases.S
