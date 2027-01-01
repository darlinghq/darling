/* SPDX-License-Identifier: GPL-3.0-only */
/* A recording stand-in for the eleven flat functions of the m68k_bridge table, to test the table (hl gen/m68k_bridge.c)
 * and nothing else: every call is appended to the file M68K_FAKE_LOG names (name and arguments, hex), and what it answers
 * is a hash of the function and all its arguments, so a swapped row, a wrong slot, a lost or shifted argument or a
 * misplaced out changes what the guest prints. A first argument whose high half is 0xbad0 is an error: -65, with the
 * out written all the same (the bridge must write an out back whatever the result). m68kb_clock_sync(0x7e57c0de) answers the number of calls so
 * far. With -DM68K_FLAT_H the classic lane's header is included, so that a prototype that drifts from it does not build. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef M68K_FAKE_OPEN
#include "m68k_bridge.h" /* the whole header of the classic lane: m68kb_host, m68kb_open */
#elif defined(M68K_FLAT_H)
#include "m68k_bridge_flat.h"
#endif

#define PROBE 0x7e57c0deu
#define BADOUT(first) (((first) >> 16) == 0xbad0u)
static unsigned calls;

static uint32_t rec(const char *name, int n, const uint32_t *a)
{
	uint32_t h = 2166136261u;
	calls++;
	for (const char *s = name; *s; s++) h = (h ^ (uint8_t)*s) * 16777619u;
	for (int i = 0; i < n; i++) h = (h ^ a[i]) * 16777619u;
	const char *path = getenv("M68K_FAKE_LOG");
	FILE *f = path ? fopen(path, "a") : NULL;
	if (f) {
		fputs(name, f);
		for (int i = 0; i < n; i++) fprintf(f, " %08x", a[i]);
		fputc('\n', f);
		fclose(f);
	}
	return h ^ h >> 15;
}
#define OUTS(first, h, out) (*(out) = (h) ^ 0x9e3779b9u, BADOUT(first) ? -65 : 0)
#define PLAIN(first, h) (BADOUT(first) ? -65 : (first) == PROBE ? (int32_t)calls : (int32_t)((h) & 0x7fffffffu))

int32_t m68kb_create(uint32_t model, uint32_t lowmem, uint32_t stubs, uint32_t nstubs, uint32_t zone, uint32_t *handle)
{ const uint32_t a[] = { model, lowmem, stubs, nstubs, zone }; const uint32_t h = rec("m68kb_create", 5, a); return OUTS(model, h, handle); }
int32_t m68kb_set_time_zone(uint32_t handle, uint32_t seconds)
{ const uint32_t a[] = { handle, seconds }; const uint32_t h = rec("m68kb_set_time_zone", 2, a); return PLAIN(handle, h); }
int32_t m68kb_run(uint32_t handle, uint32_t regs, uint32_t budget, uint32_t *event)
{ const uint32_t a[] = { handle, regs, budget }; const uint32_t h = rec("m68kb_run", 3, a); return OUTS(handle, h, event); }
int32_t m68kb_destroy(uint32_t handle)
{ const uint32_t a[] = { handle }; const uint32_t h = rec("m68kb_destroy", 1, a); return PLAIN(handle, h); }
int32_t m68kb_fault_address(uint32_t handle, uint32_t *address)
{ const uint32_t a[] = { handle }; const uint32_t h = rec("m68kb_fault_address", 1, a); return OUTS(handle, h, address); }
int32_t m68kb_set_address_bits(uint32_t handle, uint32_t bits, uint32_t *ok)
{ const uint32_t a[] = { handle, bits }; const uint32_t h = rec("m68kb_set_address_bits", 2, a); return OUTS(handle, h, ok); }
int32_t m68kb_set_stub(uint32_t handle, uint32_t stub, uint32_t kind, uint32_t *ok)
{ const uint32_t a[] = { handle, stub, kind }; const uint32_t h = rec("m68kb_set_stub", 3, a); return OUTS(handle, h, ok); }
int32_t m68kb_trace_enabled(uint32_t handle, uint32_t *on)
{ const uint32_t a[] = { handle }; const uint32_t h = rec("m68kb_trace_enabled", 1, a); return OUTS(handle, h, on); }
int32_t m68kb_trace_set_lowmem_map(uint32_t handle, uint32_t bitmap, uint32_t bytes)
{ const uint32_t a[] = { handle, bitmap, bytes }; const uint32_t h = rec("m68kb_trace_set_lowmem_map", 3, a); return PLAIN(handle, h); }
int32_t m68kb_trace_set_traps(uint32_t handle, uint32_t entries, uint32_t count)
{ const uint32_t a[] = { handle, entries, count }; const uint32_t h = rec("m68kb_trace_set_traps", 3, a); return PLAIN(handle, h); }
int32_t m68kb_clock_sync(uint32_t handle)
{ const uint32_t a[] = { handle }; const uint32_t h = rec("m68kb_clock_sync", 1, a); return PLAIN(handle, h); }

#ifdef M68K_FAKE_OPEN
/* Stands in for the provider's open (HL_BRIDGE_M68K hosts): it takes the window the host gives and logs that it was given a usable
 * one: exactly 4 GiB, a guard, and a pin that accepts the guest's stack and refuses the zero page. */
int32_t m68kb_open(const struct m68kb_host *h)
{
	const int ok = h && h->base && h->pin && h->unpin && h->guest_size == 1ull << 32 && h->guard_after >= 4096;
	const char *path = getenv("M68K_FAKE_LOG");
	FILE *f = path ? fopen(path, "a") : NULL;
	if (f) { fputs(ok ? "m68kb_open window-ok\n" : "m68kb_open window-bad\n", f); fclose(f); }
	return ok ? M68KB_OK : M68KB_E_WINDOW;
}
int32_t m68kb_close(void) { return M68KB_OK; }
#endif
