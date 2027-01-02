/* SPDX-License-Identifier: GPL-3.0-only */
/* A MODEL, NOT THE BRIDGE: it proves nothing about the real bridge or its table (video's m68k_bridge.hostlib). It exists for the host
   test of the proof, as long as that table does not exist, and goes when the table's own test takes its place.
   What it models: each call of the wrapper reaches the provider shim with its arguments as they are, and what the shim answers in an
   out parameter is written to the guest's word. Here the guest is the host (little-endian arm64), so the word is the value itself.
   What it hides, and the proof on this host therefore does not test: the swap of an out value to the guest's big-endian order; the
   passing of the arguments in r3 to r8 (and their copy back); the 4 KiB pieces of a guest's mmap (the window gives 16 KiB ones, so the
   region's alignment is the host's); calls from the host to the guest (Mixed Mode, PowerPC to 68k), which the wrapper does not offer
   in this scope and no row exercises.
   Outs that a row reads: m68kb_create (handle), m68kb_run (event), m68kb_fault_address. NOT covered by any row, as cfm_m68k.c does not
   call them: m68kb_set_time_zone (the wrapper calls it once a minute, between slices), m68kb_set_address_bits and its *ok,
   m68kb_set_stub and its *ok, m68kb_trace_enabled and its *on, m68kb_trace_set_lowmem_map, m68kb_trace_set_traps, m68kb_clock_sync.
   The defects of the bridge are planted in this file (the patches in planted/, each with the rows it must fail). */
#include <stdint.h>

#include "m68k_bridge.h"

#define OUT(p, v) (*(p) = (v))

int32_t proof_bridge_create(uint32_t model, uint32_t lowmem, uint32_t stubs, uint32_t nstubs, uint32_t zone, uint32_t *handle)
{
	uint32_t h = 0;
	int32_t r = m68kb_create(model, lowmem, stubs, nstubs, zone, &h);

	OUT(handle, h);
	return r;
}

int32_t proof_bridge_set_time_zone(uint32_t handle, uint32_t seconds)
{
	return m68kb_set_time_zone(handle, seconds);
}

int32_t proof_bridge_run(uint32_t handle, uint32_t regs, uint32_t budget, uint32_t *event)
{
	uint32_t e = 0;
	int32_t r = m68kb_run(handle, regs, budget, &e);

	OUT(event, e);
	return r;
}

int32_t proof_bridge_destroy(uint32_t handle)
{
	return m68kb_destroy(handle);
}

int32_t proof_bridge_fault_address(uint32_t handle, uint32_t *address)
{
	uint32_t a = 0;
	int32_t r = m68kb_fault_address(handle, &a);

	OUT(address, a);
	return r;
}

int32_t proof_bridge_set_address_bits(uint32_t handle, uint32_t bits, uint32_t *ok)
{
	uint32_t o = 0;
	int32_t r = m68kb_set_address_bits(handle, bits, &o);

	OUT(ok, o);
	return r;
}

int32_t proof_bridge_set_stub(uint32_t handle, uint32_t stub, uint32_t kind, uint32_t *ok)
{
	uint32_t o = 0;
	int32_t r = m68kb_set_stub(handle, stub, kind, &o);

	OUT(ok, o);
	return r;
}

int32_t proof_bridge_trace_enabled(uint32_t handle, uint32_t *on)
{
	uint32_t o = 0;
	int32_t r = m68kb_trace_enabled(handle, &o);

	OUT(on, o);
	return r;
}

int32_t proof_bridge_trace_set_lowmem_map(uint32_t handle, uint32_t bitmap, uint32_t bytes)
{
	return m68kb_trace_set_lowmem_map(handle, bitmap, bytes);
}

int32_t proof_bridge_trace_set_traps(uint32_t handle, uint32_t entries, uint32_t count)
{
	return m68kb_trace_set_traps(handle, entries, count);
}

int32_t proof_bridge_clock_sync(uint32_t handle)
{
	return m68kb_clock_sync(handle);
}
