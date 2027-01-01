/*
This file is part of Darling.

Copyright (C) 2026 Darling contributors

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <stdatomic.h>
#include <unistd.h>
#include "m68k_bridge.h"
#include "emu_m68k_window.h"

#define FOUR_GIB (1ULL << 32)

// ---- the window (what the host gave us) ----------------------------------------------------------------------------------
// g_window_state is WINDOW_OPEN only when g_window is whole: open stores it last (release), every call loads it first (acquire).
enum { WINDOW_CLOSED, WINDOW_OPENING, WINDOW_OPEN };
static struct m68kb_host g_window;
static atomic_int g_window_state;

// ---- the checks of guest addresses ---------------------------------------------------------------------------------------
// A guest range [address, address + length) is inside the guest's 4 GiB (the window's size, when that is less: open refuses it),
// computed in 64 bits, so that no sum wraps. Length 0 is inside at any address up to the end.
static int range_ok(uint64_t address, uint64_t length, uint64_t limit)
{
	return address <= limit && length <= limit - address;
}

// ---- pinning ---------------------------------------------------------------------------------------------------------------
// Pinned ranges are the host's to refuse: the range is pinned, used, unpinned with the same arguments.
static int32_t pin(uint32_t address, uint32_t length, uint32_t write)
{
	return g_window.pin(address, length, write ? M68KB_R | M68KB_W : M68KB_R) == 0 ? M68KB_OK : M68KB_E_INVAL;
}
static void unpin(uint32_t address, uint32_t length, uint32_t write)
{
	(void) write;
	g_window.unpin(address, length);
}

// ---- the handle table ----------------------------------------------------------------------------------------------------
// A slot is FREE, CREATING (one creator owns it), LIVE, or DESTROYING (one destroyer owns it). `busy` is 1 while a call or the destroy is in the slot.
// A call takes `busy` with a compare-exchange and gives it back, and never waits. The generation changes only while the slot is not
// LIVE and nobody is in it, so a handle of an earlier life never matches. A call is alone in the slot: another thread,
// or a signal handler of the same thread, that calls on the handle gets BUSY (the engine is not reentrant, and there is no
// callback from the engine that could make a nested run legitimate; a run that follows an event is a new call).
enum { SLOT_FREE, SLOT_CREATING, SLOT_LIVE, SLOT_DESTROYING };
#define GENERATION_MASK (UINT32_MAX >> M68KB_HANDLE_INDEX_BITS)

struct slot {
	_Atomic int state;
	_Atomic int busy;
	atomic_uint generation; // 1 to GENERATION_MASK, never 0
	m68k_ctx* ctx;
	uint32_t model, nstubs, lowmem;
};
static struct slot g_slots[M68KB_MAX_HANDLES];

static uint32_t handle_of(unsigned index, uint32_t generation) { return (generation << M68KB_HANDLE_INDEX_BITS) | index; }

// Takes the handle for a call: the slot if the handle is live and free of another thread's call (or in this thread's own, for a
// nested one), or NULL with the code in *error.
static struct slot* enter(uint32_t handle, int32_t* error)
{
	if (atomic_load_explicit(&g_window_state, memory_order_acquire) != WINDOW_OPEN)
	{
		*error = M68KB_E_WINDOW;
		return NULL;
	}
	struct slot* s = &g_slots[handle & (M68KB_MAX_HANDLES - 1)];
	const uint32_t generation = handle >> M68KB_HANDLE_INDEX_BITS;
	int idle = 0;
	if (!atomic_compare_exchange_strong(&s->busy, &idle, 1))
	{
		// a call or a destroy in progress. A handle that is no handle at all is not "busy": only a live one is, so that a
		// stale handle gets the same answer whoever else is running.
		*error = atomic_load(&s->state) == SLOT_LIVE && atomic_load(&s->generation) == generation ? M68KB_E_BUSY : M68KB_E_HANDLE;
		return NULL;
	}
	if (generation == 0 || atomic_load(&s->state) != SLOT_LIVE || atomic_load(&s->generation) != generation)
	{
		atomic_store(&s->busy, 0);
		*error = M68KB_E_HANDLE;
		return NULL;
	}
	return s;
}

static void leave(struct slot* s)
{
	atomic_store(&s->busy, 0);
}

// ---- open and close ------------------------------------------------------------------------------------------------------
int32_t m68kb_open(const struct m68kb_host* host)
{
	if (!host || !host->pin || !host->unpin)
		return M68KB_E_INVAL;
	const uint64_t page = (uint64_t) sysconf(_SC_PAGESIZE);
	// a base of 0 (the engine's own base 0 is the host's low 4 GiB, with its own rules: not a window), a base that is not a page, a window that is not the guest's 4 GiB, a guard under a page or not whole pages, and a window
	// that wraps around the address space or does not fit a pointer
	if (!host->base || ((uintptr_t) host->base & (page - 1)) || host->guest_size != FOUR_GIB || host->guard_after < page
		|| (host->guard_after & (page - 1)) || (uint64_t) (uintptr_t) host->base > UINT64_MAX - (host->guest_size + host->guard_after))
		return M68KB_E_WINDOW;
	int expected = WINDOW_CLOSED;
	if (!atomic_compare_exchange_strong(&g_window_state, &expected, WINDOW_OPENING))
		return M68KB_E_WINDOW;
	g_window = *host;
	atomic_store_explicit(&g_window_state, WINDOW_OPEN, memory_order_release);
	return M68KB_OK;
}

int32_t m68kb_close(void)
{
	if (atomic_load(&g_window_state) != WINDOW_OPEN)
		return M68KB_E_WINDOW;
	for (unsigned i = 0; i < M68KB_MAX_HANDLES; i++)
		if (atomic_load(&g_slots[i].state) != SLOT_FREE)
			return M68KB_E_BUSY;
	atomic_store(&g_window_state, WINDOW_CLOSED);
	return M68KB_OK;
}

// ---- the flat functions --------------------------------------------------------------------------------------------------
int32_t m68kb_create(uint32_t model, uint32_t lowmem, uint32_t stubs, uint32_t nstubs, uint32_t zone_seconds, uint32_t* handle)
{
	if (handle)
		*handle = 0;
	if (atomic_load_explicit(&g_window_state, memory_order_acquire) != WINDOW_OPEN)
		return M68KB_E_WINDOW;
	if (!handle)
		return M68KB_E_INVAL;
	// the engine's own limits, here too: its checks end in a message and NULL, and a 68000's 24-bit addresses must reach the stubs
	const uint64_t limit = model <= M68K_MODEL_68010 ? 1ULL << 24 : FOUR_GIB;
	if (model > M68K_MODEL_68040 || lowmem < M68K_LOWMEM_SIZE || (lowmem & 3) || !range_ok(lowmem, M68K_LOWMEM_SIZE, FOUR_GIB)
		|| stubs < M68K_LOWMEM_SIZE || (stubs & 1) || nstubs == 0 || !range_ok(stubs, 2ULL * nstubs, limit))
		return M68KB_E_INVAL;
	for (unsigned i = 0; i < M68KB_MAX_HANDLES; i++)
	{
		struct slot* s = &g_slots[i];
		int free_state = SLOT_FREE;
		if (!atomic_compare_exchange_strong(&s->state, &free_state, SLOT_CREATING))
			continue;
		// the engine stores the zone and its stamp in the block of low memory while it is created, outside any fault guard
		if (pin(lowmem, M68K_LOWMEM_SIZE, 1) != M68KB_OK)
		{
			atomic_store(&s->state, SLOT_FREE);
			return M68KB_E_INVAL;
		}
		m68k_ctx* ctx = m68k_create_window_zone(model, (uintptr_t) g_window.base, g_window.guest_size + g_window.guard_after, lowmem, stubs, nstubs,
			(int32_t) zone_seconds);
		unpin(lowmem, M68K_LOWMEM_SIZE, 1);
		if (!ctx)
		{
			atomic_store(&s->state, SLOT_FREE);
			return M68KB_E_INVAL;
		}
		uint32_t generation = (atomic_load(&s->generation) + 1) & GENERATION_MASK;
		if (generation == 0)
			generation = 1;
		atomic_store(&s->generation, generation);
		s->ctx = ctx;
		s->model = model;
		s->nstubs = nstubs;
		s->lowmem = lowmem;
		atomic_store_explicit(&s->state, SLOT_LIVE, memory_order_release);
		*handle = handle_of(i, generation);
		return M68KB_OK;
	}
	return M68KB_E_TABLE;
}

int32_t m68kb_run(uint32_t handle, uint32_t regs, uint32_t budget, uint32_t* event)
{
	if (event)
		*event = 0;
	int32_t error;
	struct slot* s = enter(handle, &error);
	if (!s)
		return error;
	// 4-aligned, above the block of low memory, the whole block inside the 4 GiB: what the engine wants of it (it says FAULT
	// otherwise, but an address of ours that does not fit is no guest's fault). Budget 0 is no limit to the engine.
	if (!event || regs < M68K_LOWMEM_SIZE || (regs & 3) || !range_ok(regs, M68KB_REGS_SIZE, FOUR_GIB) || budget == 0
		|| budget > M68KB_BUDGET_MAX)
		error = M68KB_E_INVAL;
	else if ((error = pin(regs, M68KB_REGS_SIZE, 1)) == M68KB_OK)
	{
		*event = m68k_run(s->ctx, regs, budget);
		unpin(regs, M68KB_REGS_SIZE, 1);
	}
	leave(s);
	return error;
}

int32_t m68kb_destroy(uint32_t handle)
{
	if (atomic_load_explicit(&g_window_state, memory_order_acquire) != WINDOW_OPEN)
		return M68KB_E_WINDOW;
	struct slot* s = &g_slots[handle & (M68KB_MAX_HANDLES - 1)];
	const uint32_t generation = handle >> M68KB_HANDLE_INDEX_BITS;
	int live = SLOT_LIVE;
	if (generation == 0 || !atomic_compare_exchange_strong(&s->state, &live, SLOT_DESTROYING))
		return M68KB_E_HANDLE;
	// the generation does not change while the slot is DESTROYING: the handle is of this life or it is not
	if (atomic_load(&s->generation) != generation)
	{
		atomic_store(&s->state, SLOT_LIVE);
		return M68KB_E_HANDLE;
	}
	int idle = 0;
	if (!atomic_compare_exchange_strong(&s->busy, &idle, 1))
	{
		atomic_store(&s->state, SLOT_LIVE);
		return M68KB_E_BUSY;
	}
	m68k_destroy(s->ctx);
	s->ctx = NULL;
	atomic_store_explicit(&s->state, SLOT_FREE, memory_order_release);
	atomic_store(&s->busy, 0);
	return M68KB_OK;
}

#define WITH_HANDLE(s, handle, out) \
	if (out) \
		*(out) = 0; \
	int32_t error; \
	struct slot* s = enter(handle, &error); \
	if (!s) \
		return error

int32_t m68kb_fault_address(uint32_t handle, uint32_t* address)
{
	WITH_HANDLE(s, handle, address);
	if (!address)
		error = M68KB_E_INVAL;
	else
	{
		*address = m68k_fault_address(s->ctx);
		error = M68KB_OK;
	}
	leave(s);
	return error;
}

int32_t m68kb_set_address_bits(uint32_t handle, uint32_t bits, uint32_t* ok)
{
	WITH_HANDLE(s, handle, ok);
	if (!ok || (bits != 24 && bits != 32))
		error = M68KB_E_INVAL;
	else
	{
		*ok = m68k_set_address_bits(s->ctx, bits);
		error = M68KB_OK;
	}
	leave(s);
	return error;
}

int32_t m68kb_set_stub(uint32_t handle, uint32_t stub, uint32_t kind, uint32_t* ok)
{
	WITH_HANDLE(s, handle, ok);
	if (!ok || stub == 0 || stub >= s->nstubs
		|| (kind != M68K_STUB_NONE && kind != M68K_STUB_PACK4 && kind != M68K_STUB_PACK5 && kind != M68K_STUB_PACK7
			&& kind != M68K_STUB_SANE_HALT))
		error = M68KB_E_INVAL;
	else
	{
		*ok = m68k_set_stub(s->ctx, stub, kind);
		error = M68KB_OK;
	}
	leave(s);
	return error;
}

int32_t m68kb_trace_enabled(uint32_t handle, uint32_t* on)
{
	WITH_HANDLE(s, handle, on);
	if (!on)
		error = M68KB_E_INVAL;
	else
	{
		*on = m68k_trace_enabled(s->ctx);
		error = M68KB_OK;
	}
	leave(s);
	return error;
}

int32_t m68kb_trace_set_lowmem_map(uint32_t handle, uint32_t bitmap, uint32_t bytes)
{
	WITH_HANDLE(s, handle, (uint32_t*) NULL);
	// the engine takes exactly M68K_LOWMEM_SIZE / 8 bytes, at or above the block of low memory
	if (bitmap < M68K_LOWMEM_SIZE || bytes != M68K_LOWMEM_SIZE / 8 || !range_ok(bitmap, bytes, FOUR_GIB))
		error = M68KB_E_INVAL;
	else
	{
		if ((error = pin(bitmap, bytes, 0)) == M68KB_OK)
		{
			if (m68k_trace_set_lowmem_map_w(s->ctx, bitmap, bytes))
				error = M68KB_E_INVAL;
			unpin(bitmap, bytes, 0);
		}
	}
	leave(s);
	return error;
}

int32_t m68kb_trace_set_traps(uint32_t handle, uint32_t entries, uint32_t count)
{
	WITH_HANDLE(s, handle, (uint32_t*) NULL);
	if (count > 0 && (entries < M68K_LOWMEM_SIZE || !range_ok(entries, (uint64_t) count * M68K_TRACE_TRAP_SIZE, FOUR_GIB)))
		error = M68KB_E_INVAL;
	else
	{
		const uint32_t bytes = count * M68K_TRACE_TRAP_SIZE; // inside 32 bits: the range was checked
		if ((error = pin(entries, bytes, 0)) == M68KB_OK)
		{
			if (m68k_trace_set_traps_w(s->ctx, entries, count))
				error = M68KB_E_INVAL;
			unpin(entries, bytes, 0);
		}
	}
	leave(s);
	return error;
}

int32_t m68kb_clock_sync(uint32_t handle)
{
	WITH_HANDLE(s, handle, (uint32_t*) NULL);
	// it stores Ticks, Time and the zone in the block of low memory, outside any fault guard
	if ((error = pin(s->lowmem, M68K_LOWMEM_SIZE, 1)) == M68KB_OK)
	{
		if (m68k_clock_sync_w(s->ctx))
			error = M68KB_E_INVAL; // the engine's own guard took a fault the pin did not see (a page changed under the call)
		unpin(s->lowmem, M68K_LOWMEM_SIZE, 1);
	}
	leave(s);
	return error;
}

int32_t m68kb_set_time_zone(uint32_t handle, uint32_t seconds_east)
{
	WITH_HANDLE(s, handle, (uint32_t*) NULL);
	// the engine keeps it and stores it in the block of low memory at the start of the next run and in the next clock sync: no
	// guest memory is touched here, so nothing is pinned
	m68k_set_time_zone(s->ctx, (int32_t) seconds_east);
	leave(s);
	return M68KB_OK;
}
