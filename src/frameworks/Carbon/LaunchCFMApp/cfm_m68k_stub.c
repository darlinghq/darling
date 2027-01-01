/* SPDX-License-Identifier: GPL-3.0-only */
/* The functions of the 68k engine (emu_m68k.h) that cfm_m68k.c calls, for a PowerPC guest on the macOS host-library bridge. The
   guest has no dyld to dlopen the engine with (cfm_m68k_dyn.c does that on Linux); it is linked to the stub library of the shim's
   table (m68kb_*, m68k_bridge.h) and these functions make the engine's calls out of the shim's flat ones. A context is the shim's
   uint32 handle (never 0) in a pointer; the guest base is the host's and never crosses.
   - A run is cut into host calls of CFM_M68K_STUB_SLICE instructions, because every call is one stop-and-go of the host: the shim
     refuses a budget of 0 and one over M68KB_BUDGET_MAX, as the engine's 0 means no limit.
   - The time zone is the guest's own (localtime_r in the guest's libc): the engine never asks the host's. It is given at create
     and again before a run when a minute has passed, so that a change of daylight saving time gets through.
   - A call the shim refuses is reported on stderr (once for a handle until a call of it succeeds), and a run that cannot go on
     ends as a FAULT with an access size of 0 at the address 0, which is no guest's fault: cfm_m68k.c says so.
   - The out values (a uint32_t pointer in each) are exactly these: m68kb_create's handle, m68kb_run's event,
     m68kb_fault_address's address, m68kb_set_address_bits' and m68kb_set_stub's ok, m68kb_trace_enabled's on. The bridge table
     must mark these, and only these, as out (a big-endian guest: the bridge swaps them back). */

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "cfm_m68k_internal.h"
#include "cfm_m68k_stub.h"
#include "m68k_bridge_flat.h"

/* The shim pins by pages of the host, up to 16 KiB: the build that has this file must build cfm_m68k.c with the region aligned to
   them (cfm_m68k_internal.h), from the one place in CMake that selects this file, or the first create is refused. */
#if CFM_M68K_REGION_ALIGN < 0x4000u
#error "CFM_M68K_REGION_ALIGN must be the host's largest page (0x4000) where cfm_m68k_stub.c is built"
#endif

#ifndef CFM_M68K_STUB_TIME
#define CFM_M68K_STUB_TIME() ((int64_t)time(NULL))
#endif
#ifndef CFM_M68K_STUB_ZONE
/* seconds east of UTC at the time t, as the guest's libc knows them (tm_gmtoff: it includes daylight saving time) */
static uint32_t guest_zone_at(time_t t)
{
	struct tm local;

	return localtime_r(&t, &local) != NULL ? (uint32_t)(int32_t)local.tm_gmtoff : 0;
}
static uint32_t guest_zone(void)
{
	return guest_zone_at(time(NULL));
}
#define CFM_M68K_STUB_ZONE() guest_zone()
#endif

#define ZONE_REFRESH_SECONDS 60

/* One per handle slot (the slot is in the handle's low bits). A handle is used by one thread at a time, as the shim requires, so
   a slot has no lock. The slot holds the WHOLE handle (its generation too), and a call on a handle that the slot does not hold, a
   stale one or NULL, touches no slot: the slot may be a live context's, run by another thread. */
struct slot {
	uint32_t handle;  /* 0: free */
	uint32_t slice;
	int64_t zone_at;
	uint32_t zone;
	int reported;  /* a refusal was printed for this handle, and no call has succeeded since */
};
static struct slot g_slots[M68KB_MAX_HANDLES];
static unsigned g_stray_reports;  /* refusals of handles that hold no slot, printed at most 3 times */
static unsigned g_create_reports;  /* refused creates, printed at most 3 times, apart from the strays: they cannot silence one */

/* The handle is a 32-bit number that lives in the guest's pointer, and cfm_m68k.c keeps it there: no guest pointer is narrower */
_Static_assert(sizeof(void *) >= sizeof(uint32_t), "a handle does not fit a pointer");

static uint32_t handle_of(const m68k_ctx *ctx)
{
	return (uint32_t)(uintptr_t)ctx;
}

/* the slot of a live handle, or NULL for NULL, a stale or a never made one */
static struct slot *slot_of(uint32_t handle)
{
	struct slot *s = &g_slots[handle & (M68KB_MAX_HANDLES - 1u)];

	return handle != 0 && s->handle == handle ? s : NULL;
}

static const char *why(int32_t code)
{
	if (code <= -1 && code >= -8)  /* HL_E_*, the bridge's own codes (hostlib/hl_flat.h), not the shim's */
		return "the host-library bridge refused the call (a stub or a table that the host did not accept)";
	switch (code) {
	case M68KB_E_INVAL: return "a bad argument, or memory the host would not pin";
	case M68KB_E_HANDLE: return "a handle that is not live";
	case M68KB_E_WINDOW: return "the host has no guest window open for the engine";
	case M68KB_E_BUSY: return "the engine is in use by another call";
	case M68KB_E_TABLE: return "no engine left (all handles are in use)";
	default: return "an unknown error";
	}
}

/* One line on stderr for a refusal of a handle with a slot, then none for that handle until a call of it succeeds (a caller that
   retries on BUSY must not print without end; a call that alternates refused and done prints at each refusal). A refusal with no slot
   (a stale handle, NULL, a failed create) has its own count, `stray`, and at most 3 lines in a process. */
static void refused(struct slot *s, unsigned *stray, const char *call, uint32_t handle, int32_t code)
{
	if (s != NULL ? s->reported : *stray >= 3)
		return;
	if (s != NULL)
		s->reported = 1;
	else
		(*stray)++;
	fprintf(stderr, "LaunchCFMApp: the 68k engine refused %s of handle 0x%x: %s (%d)\n", call, (unsigned)handle, why(code), (int)code);
}

/* The guest address a as a pointer (the guest's memory is the process's memory). A host test that keeps the guest in a window says
   where. */
#ifndef CFM_M68K_STUB_GUEST
#define CFM_M68K_STUB_GUEST(a) ((const uint8_t *)(uintptr_t)(a))
#endif

/* Whether the run that just ended with POLL left the CPU halted (M68K_PENDING_HALTED, in the block: big-endian, at offset
   offsetof(struct m68k_regs, pending)). A halted CPU, or a fetch that the MMU refuses, ends a run with POLL at once however much
   budget is left, and the next run does the same: that POLL is the run's end and not a slice's. */
static int halted(uint32_t regs)
{
	const uint8_t *p = CFM_M68K_STUB_GUEST(regs + (uint32_t)offsetof(struct m68k_regs, pending));

	return (((uint32_t)p[0] << 8 | p[1]) & M68K_PENDING_HALTED) != 0;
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
		refused(NULL, &g_create_reports, "create", 0, st != M68KB_OK ? st : M68KB_E_HANDLE);
		return NULL;
	}
	g_slots[handle & (M68KB_MAX_HANDLES - 1u)] = (struct slot){ .handle = handle, .slice = slice_from_env(),
		.zone_at = CFM_M68K_STUB_TIME(), .zone = zone };
	return (m68k_ctx *)(uintptr_t)handle;
}

/* the zone again, once a minute, between two calls */
static void refresh_zone(uint32_t handle, struct slot *s)
{
	int64_t now = CFM_M68K_STUB_TIME();
	uint32_t zone;
	int32_t st;

	if (now - s->zone_at < ZONE_REFRESH_SECONDS && now >= s->zone_at)
		return;
	s->zone_at = now;
	zone = CFM_M68K_STUB_ZONE();
	if (zone == s->zone)
		return;
	st = m68kb_set_time_zone(handle, zone);
	if (st == M68KB_OK)
		s->zone = zone;
	else
		refused(s, &g_stray_reports, "set_time_zone", handle, st);  /* the old zone stays, and it is tried again in a minute */
}

uint32_t CFM_M68K_STUB_NAME(m68k_run)(m68k_ctx *ctx, uint32_t regs, uint32_t budget)
{
	const uint32_t handle = handle_of(ctx);
	struct slot *s = slot_of(handle);
	const uint32_t slice = s != NULL ? s->slice : CFM_M68K_STUB_SLICE;
	uint32_t left = budget;

	for (;;) {
		uint32_t n = budget == 0 || left > slice ? slice : left;
		uint32_t event = 0;
		int32_t st;

		if (s != NULL)
			refresh_zone(handle, s);
		st = m68kb_run(handle, regs, n, &event);
		if (st != M68KB_OK) {
			/* a FAULT of size 0 at address 0 is no guest's: cfm_m68k.c says so. No slot is written: the handle may be a stale
			   one, and the slot a live context's that another thread runs. */
			refused(s, &g_stray_reports, "run", handle, st);
			return M68K_EVENT(M68K_EVENT_FAULT, 0);
		}
		if (s != NULL)
			s->reported = 0;
		if (M68K_EVENT_KIND(event) != M68K_EVENT_POLL)
			return event;
		/* the run ends here, not the slice: the CPU is halted, and every call would end the same */
		if (halted(regs))
			return event;
		if (budget != 0) {
			left -= n;
			if (left == 0)
				return event;
		}
	}
}

/* NULL is nothing to destroy, as the engine's own m68k_destroy has it. A destroy that the shim refuses (BUSY: a call is in progress
   on the handle) leaves the slot and the handle as they are, so that the caller can destroy again; the line on stderr says so once. */
void CFM_M68K_STUB_NAME(m68k_destroy)(m68k_ctx *ctx)
{
	const uint32_t handle = handle_of(ctx);
	struct slot *s = slot_of(handle);
	int32_t st;

	if (handle == 0)
		return;
	st = m68kb_destroy(handle);
	if (st != M68KB_OK)
		refused(s, &g_stray_reports, "destroy", handle, st);
	else if (s != NULL)
		s->handle = 0;
}

/* The address of the last fault of the context, or 0 for a handle that the shim refuses. A refused run leaves the last guest fault
   as it was: the event (size 0) is what says that the run did not happen. */
uint32_t CFM_M68K_STUB_NAME(m68k_fault_address)(const m68k_ctx *ctx)
{
	uint32_t address = 0;

	return m68kb_fault_address(handle_of(ctx), &address) == M68KB_OK ? address : 0;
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
