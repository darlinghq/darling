/* SPDX-License-Identifier: GPL-3.0-only */
/* The bridge's trap numbers, in one place that the host (hl_bind), the manifest tool (hl_dump), the stub generator
 * and the table checker all read. Library k owns the HL_LIB_SLOTS numbers from HL_LIB_BASE(k); a number no table owns is
 * HL_E_FAULT. The indices below are agreed with the classic lane and never change once stubs exist. */
#ifndef HL_SLOTS_H
#define HL_SLOTS_H
#include <stdint.h>

#define HL_NR_BASE 0x44420000u
#define HL_LIB_SLOTS 4096u
#define HL_LIB_COUNT 16u
#define HL_NR_LAST (HL_NR_BASE + HL_LIB_COUNT * HL_LIB_SLOTS - 1u)
#define HL_LIB_BASE(k) (HL_NR_BASE + (uint32_t)(k) * HL_LIB_SLOTS)

#define HL_LIB_LIBDARLINGHOST 0u
#define HL_LIB_M68K_BRIDGE 1u
/* the test libraries of the bridge's own suites sit at the top, away from the real ones */
#define HL_LIB_TEST_TRIVIAL 14u
#define HL_LIB_TEST_TINY 15u
#endif
