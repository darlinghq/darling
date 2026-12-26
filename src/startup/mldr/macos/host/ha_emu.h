/* SPDX-License-Identifier: GPL-3.0-only */
/* HA-emu: which guest architecture runs natively on this host (every other guest goes through an emulator).
 * dmac/dmac_pick.c (dmac_engine_for) holds the engine per guest. Engine matrix (plan section 9.2): arm64 hosts run x86_64 and i386 on FEX, ppc on Dolphin
 * JitArm64; x86_64 hosts run arm64 on dynarmic (not built), i386 by compat mode (unproven), ppc on Dolphin Jit64; m68k is Moira. */
#ifndef MACMLDR_HA_EMU_H
#define MACMLDR_HA_EMU_H

enum ha_guest { HA_GUEST_ARM64, HA_GUEST_X86_64 };

#if defined(__aarch64__)
#define HA_EMU_NATIVE_GUEST HA_GUEST_ARM64
#elif defined(__x86_64__)
#define HA_EMU_NATIVE_GUEST HA_GUEST_X86_64
#else
#error "unsupported host architecture"
#endif

#endif
