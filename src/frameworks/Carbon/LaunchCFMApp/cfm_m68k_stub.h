/* SPDX-License-Identifier: GPL-3.0-only */
/* The 68k engine for a PowerPC guest on the macOS host-library bridge (cfm_m68k_stub.c): the functions of emu_m68k.h that
   cfm_m68k.c calls, as the guest calls them, over the provider shim's flat calls (m68k_bridge.h). Only the names here are
   configurable: a host test links the shim and the engine into one process, where the engine's own m68k_create and the rest must
   stay, so it builds cfm_m68k_stub.c with CFM_M68K_STUB_NAME(n) as another name. */
#ifndef CFM_M68K_STUB_H
#define CFM_M68K_STUB_H

#include <stdint.h>
#include "emu_m68k.h"

#ifndef CFM_M68K_STUB_NAME
#define CFM_M68K_STUB_NAME(n) n
#endif

/* The instructions of one host call: a run is cut into calls of this size (DARLING_M68K_SLICE changes it, 1 to
   M68KB_BUDGET_MAX). The engine counts instructions, not time; 20,000 are about a millisecond (the shim's own measurement, tests/mldr/m68kb_bench.c). */
#define CFM_M68K_STUB_SLICE 20000u

m68k_ctx *CFM_M68K_STUB_NAME(m68k_create)(uint32_t model, uint32_t lowmem, uint32_t stubs, uint32_t nstubs);
/* budget 0: until an event that is not POLL. budget N: calls that add up to N instructions, then POLL if nothing else came first. */
uint32_t CFM_M68K_STUB_NAME(m68k_run)(m68k_ctx *ctx, uint32_t regs, uint32_t budget);
void CFM_M68K_STUB_NAME(m68k_destroy)(m68k_ctx *ctx);
uint32_t CFM_M68K_STUB_NAME(m68k_fault_address)(const m68k_ctx *ctx);
uint32_t CFM_M68K_STUB_NAME(m68k_set_address_bits)(m68k_ctx *ctx, uint32_t bits);
uint32_t CFM_M68K_STUB_NAME(m68k_set_stub)(m68k_ctx *ctx, uint32_t stub, uint32_t kind);
uint32_t CFM_M68K_STUB_NAME(m68k_trace_enabled)(const m68k_ctx *ctx);
void CFM_M68K_STUB_NAME(m68k_trace_set_lowmem_map)(m68k_ctx *ctx, uint32_t bitmap_addr, uint32_t bitmap_bytes);
void CFM_M68K_STUB_NAME(m68k_trace_set_traps)(m68k_ctx *ctx, uint32_t entries_addr, uint32_t count);

#endif
