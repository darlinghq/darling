/* SPDX-License-Identifier: GPL-3.0-only */
/* The functions of the 68k engine (emu_m68k.h) that cfm_m68k.c calls, for a PowerPC guest on the macOS host-library bridge. The
   guest has no dyld to dlopen the engine with (cfm_m68k_dyn.c does that on Linux); it is linked to the stub library of the shim's
   table (m68kb_*, m68k_bridge.h) and these functions make the engine's calls out of the shim's flat ones. A context is the shim's
   uint32 handle (never 0) in a pointer; the guest base is the host's and never crosses.
   - A run is cut into host calls of CFM_M68K_STUB_SLICE instructions, because every call is one stop-and-go of the host: the shim
     refuses a budget of 0 and one over M68KB_BUDGET_MAX, as the engine's 0 means no limit.
   - The time zone is the guest's own (localtime_r in the guest's libc): the engine never asks the host's. It is given at create
     and again before a run when a minute has passed, so that a change of daylight saving time gets through.
   - A call the shim refuses is reported once on stderr, and a run that cannot go on ends as a FAULT with an access size of 0 at
     the address 0, which m68k_fault_address answers: it is not a guest fault, and the message says so. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "cfm_m68k_stub.h"
#include "m68k_bridge.h"

#ifndef CFM_M68K_STUB_TIME
#define CFM_M68K_STUB_TIME() ((int64_t)time(NULL))
#endif
#ifndef CFM_M68K_STUB_ZONE
/* seconds east of UTC now, as the guest's libc knows them */
static uint32_t guest_zone(void)
{
	time_t now = time(NULL);
	struct tm local;

	return localtime_r(&now, &local) != NULL ? (uint32_t)(int32_t)local.tm_gmtoff : 0;
}
#define CFM_M68K_STUB_ZONE() guest_zone()
#endif

#define ZONE_REFRESH_SECONDS 60

/* One per handle slot (the slot is in the handle's low bits). A handle is used by one thread at a time, as the shim requires, so
   a slot has no lock. */
struct slot {
	uint32_t slice;
	int64_t zone_at;
	uint32_t zone;
	int refused;  /* the last run was refused by the shim: its fault address is not a guest's */
};
static struct slot g_slots[M68KB_MAX_HANDLES];

static uint32_t handle_of(const m68k_ctx *ctx)
{
	return (uint32_t)(uintptr_t)ctx;
}

static struct slot *slot_of(uint32_t handle)
{
	return &g_slots[handle & (M68KB_MAX_HANDLES - 1u)];
}

static const char *why(int32_t code)
{
	switch (code) {
	case M68KB_E_INVAL: return "a bad argument, or memory the host would not pin";
	case M68KB_E_HANDLE: return "a handle that is not live";
	case M68KB_E_WINDOW: return "the host has no guest window open for the engine";
	case M68KB_E_BUSY: return "the engine is in use by another call";
	case M68KB_E_TABLE: return "no engine left (all handles are in use)";
	default: return "an unknown error";
	}
}

static void refused(const char *call, int32_t code)
{
	fprintf(stderr, "LaunchCFMApp: the 68k engine refused %s: %s (%d)\n", call, why(code), (int)code);
}

static uint32_t slice_from_env(void)
{
	const char *s = getenv("DARLING_M68K_SLICE");
	char *end;
	unsigned long v;

	if (s == NULL || *s == '\0')
		return CFM_M68K_STUB_SLICE;
	v = strtoul(s, &end, 10);
	return *end == '\0' && v >= 1 && v <= M68KB_BUDGET_MAX ? (uint32_t)v : CFM_M68K_STUB_SLICE;
}

m68k_ctx *CFM_M68K_STUB_NAME(m68k_create)(uint32_t model, uint32_t lowmem, uint32_t stubs, uint32_t nstubs)
{
	uint32_t handle = 0, zone = CFM_M68K_STUB_ZONE();
	int32_t st = m68kb_create(model, lowmem, stubs, nstubs, zone, &handle);

	if (st != M68KB_OK || handle == 0) {
		refused("create", st != M68KB_OK ? st : M68KB_E_HANDLE);
		return NULL;
	}
	*slot_of(handle) = (struct slot){ .slice = slice_from_env(), .zone_at = CFM_M68K_STUB_TIME(), .zone = zone };
	return (m68k_ctx *)(uintptr_t)handle;
}

/* the zone again, once a minute, between two calls */
static void refresh_zone(uint32_t handle, struct slot *s)
{
	int64_t now = CFM_M68K_STUB_TIME();
	uint32_t zone;

	if (now - s->zone_at < ZONE_REFRESH_SECONDS && now >= s->zone_at)
		return;
	s->zone_at = now;
	zone = CFM_M68K_STUB_ZONE();
	if (zone != s->zone && m68kb_set_time_zone(handle, zone) == M68KB_OK)
		s->zone = zone;
}

uint32_t CFM_M68K_STUB_NAME(m68k_run)(m68k_ctx *ctx, uint32_t regs, uint32_t budget)
{
	const uint32_t handle = handle_of(ctx);
	struct slot *s = slot_of(handle);
	uint32_t left = budget;

	s->refused = 0;
	for (;;) {
		uint32_t n = budget == 0 || left > s->slice ? s->slice : left;
		uint32_t event = 0;
		int32_t st;

		refresh_zone(handle, s);
		st = m68kb_run(handle, regs, n, &event);
		if (st != M68KB_OK) {
			refused("run", st);
			s->refused = 1;
			return M68K_EVENT(M68K_EVENT_FAULT, 0);
		}
		if (M68K_EVENT_KIND(event) != M68K_EVENT_POLL)
			return event;
		if (budget != 0) {
			left -= n;
			if (left == 0)
				return event;
		}
	}
}

void CFM_M68K_STUB_NAME(m68k_destroy)(m68k_ctx *ctx)
{
	int32_t st = m68kb_destroy(handle_of(ctx));

	if (st != M68KB_OK)
		refused("destroy", st);
}

uint32_t CFM_M68K_STUB_NAME(m68k_fault_address)(const m68k_ctx *ctx)
{
	uint32_t address = 0;

	if (slot_of(handle_of(ctx))->refused || m68kb_fault_address(handle_of(ctx), &address) != M68KB_OK)
		return 0;
	return address;
}

/* optional calls: a refusal is the engine without the call (0), as cfm_m68k_dyn.c answers one that is missing */
uint32_t CFM_M68K_STUB_NAME(m68k_set_address_bits)(m68k_ctx *ctx, uint32_t bits)
{
	uint32_t ok = 0;

	return m68kb_set_address_bits(handle_of(ctx), bits, &ok) == M68KB_OK ? ok : 0;
}

uint32_t CFM_M68K_STUB_NAME(m68k_set_stub)(m68k_ctx *ctx, uint32_t stub, uint32_t kind)
{
	uint32_t ok = 0;

	return m68kb_set_stub(handle_of(ctx), stub, kind, &ok) == M68KB_OK ? ok : 0;
}

uint32_t CFM_M68K_STUB_NAME(m68k_trace_enabled)(const m68k_ctx *ctx)
{
	uint32_t on = 0;

	return m68kb_trace_enabled(handle_of(ctx), &on) == M68KB_OK ? on : 0;
}

void CFM_M68K_STUB_NAME(m68k_trace_set_lowmem_map)(m68k_ctx *ctx, uint32_t bitmap_addr, uint32_t bitmap_bytes)
{
	(void)m68kb_trace_set_lowmem_map(handle_of(ctx), bitmap_addr, bitmap_bytes);
}

void CFM_M68K_STUB_NAME(m68k_trace_set_traps)(m68k_ctx *ctx, uint32_t entries_addr, uint32_t count)
{
	(void)m68kb_trace_set_traps(handle_of(ctx), entries_addr, count);
}
