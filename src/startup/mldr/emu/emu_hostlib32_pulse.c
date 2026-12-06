/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// libpulse functions that lend the caller the library's own audio buffers (pulse/stream.h), for in-process i386
// code. pa_stream_begin_write gives the caller a buffer to fill and pa_stream_write takes it back; pa_stream_peek gives
// the caller recorded data, valid until pa_stream_drop. Those buffers are in memory the library maps itself, which is
// usually above 4 GiB. Then the guest gets a buffer of its own in their place:
// - pa_stream_begin_write lends a guest buffer as large as the library's; pa_stream_write of data in it copies the data
//   into the library's buffer and writes that, as the library expects. Another write or pa_stream_cancel_write ends
//   the loan.
// - pa_stream_peek lends a guest copy of the data, until pa_stream_drop.
// Other data passed to pa_stream_write is the guest's own memory, which the host reads directly.

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_hostlib32.h"
#include "emu_dlsym32.h"
#include "emu_guest_alloc32.h"
#include "emu_hostobj32.h"
#include "emu_x11_thunks.h"
#include <errno.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

extern const struct emu_hl_library emu_hl_lib_pulse;

enum loan_kind { LOAN_WRITE, LOAN_PEEK };

struct loan {
	struct loan* next;
	void* stream;
	enum loan_kind kind;
	uint32_t guest;  // the guest's buffer
	void* host;      // the library's
	size_t size;
};

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static struct loan* g_loans;

// Removes the stream's loan of `kind` from the list and returns it; NULL if there is none
static struct loan* take_loan(void* stream, enum loan_kind kind)
{
	pthread_mutex_lock(&g_lock);
	struct loan** p = &g_loans;
	while (*p != NULL && ((*p)->stream != stream || (*p)->kind != kind))
		p = &(*p)->next;
	struct loan* l = *p;
	if (l != NULL)
		*p = l->next;
	pthread_mutex_unlock(&g_lock);
	return l;
}

static void end_loan(struct loan* l)
{
	if (l == NULL)
		return;
	emu_arena32_free(l->guest, true);
	free(l);
}

// A guest buffer standing for the library's `size` bytes at `host`, lent until the stream's loan of `kind` ends; with
// `copy`, it starts with the library's data. 0 on failure.
static uint32_t lend(void* stream, enum loan_kind kind, void* host, size_t size, bool copy)
{
	end_loan(take_loan(stream, kind));
	struct loan* l = malloc(sizeof(*l));
	if (l == NULL)
		return 0;
	l->guest = emu_arena32_alloc(size ? size : 1, 0);
	if (l->guest == 0) {
		free(l);
		return 0;
	}
	if (copy && size != 0 && emu_copy_to_guest((void*)(uintptr_t)l->guest, host, size) != 0) {
		emu_arena32_free(l->guest, true);
		free(l);
		return 0;
	}
	l->stream = stream;
	l->kind = kind;
	l->host = host;
	l->size = size;
	pthread_mutex_lock(&g_lock);
	l->next = g_loans;
	g_loans = l;
	pthread_mutex_unlock(&g_lock);
	return l->guest;
}

static int guest_args(const struct emu_i386_state* st, uint32_t* w, size_t n)
{
	const uint64_t at = (uint64_t)st->esp + 4u;
	return at + 4u * n > EMU_GUEST32_TOP || emu_copy_from_guest(w, (const void*)(uintptr_t)at, 4u * n) ? -EFAULT : 0;
}

static void* stream_of(uint32_t guest)
{
	return guest ? emu_hostlib32_host_of(&emu_hl_lib_pulse, guest) : NULL;
}

// The guest's size_t: (size_t) -1 asks for as much as possible
static size_t host_size(uint32_t n)
{
	return n == UINT32_MAX ? (size_t)-1 : n;
}

// int pa_stream_begin_write(pa_stream*, void** data, size_t* nbytes)
static int thunk_begin_write(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[3], n = 0;
	if (guest_args(st, a, 3) != 0 || (a[2] != 0 && emu_copy_from_guest(&n, (const void*)(uintptr_t)a[2], 4) != 0))
		return -EFAULT;
	void* stream = stream_of(a[0]);
	void* data = NULL;
	size_t nbytes = host_size(n);
	const int r = ((int (*)(void*, void**, size_t*))host_fn)(stream, a[1] ? &data : NULL, a[2] ? &nbytes : NULL);
	st->eax = (uint32_t)r;
	if (r != 0)
		return 0;
	uint32_t guest = (uint32_t)(uintptr_t)data;
	if ((uintptr_t)data >= EMU_GUEST32_TOP) {
		guest = lend(stream, LOAN_WRITE, data, nbytes, false);
		if (guest == 0) {
			// the library's buffer stays pending: a second pa_stream_begin_write returns it again
			st->eax = (uint32_t)-1;
			return 0;
		}
	} else {
		end_loan(take_loan(stream, LOAN_WRITE));
	}
	const uint32_t gn = (uint32_t)nbytes;
	if ((a[1] != 0 && emu_copy_to_guest((void*)(uintptr_t)a[1], &guest, 4) != 0) ||
	    (a[2] != 0 && emu_copy_to_guest((void*)(uintptr_t)a[2], &gn, 4) != 0))
		return -EFAULT;
	return 0;
}

// int pa_stream_cancel_write(pa_stream*)
static int thunk_cancel_write(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[1];
	if (guest_args(st, a, 1) != 0)
		return -EFAULT;
	void* stream = stream_of(a[0]);
	end_loan(take_loan(stream, LOAN_WRITE));
	st->eax = (uint32_t)((int (*)(void*))host_fn)(stream);
	return 0;
}

// int pa_stream_write(pa_stream*, const void* data, size_t nbytes, pa_free_cb_t free_cb, int64_t offset,
//     pa_seek_mode_t seek)
static int thunk_write(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[7];
	if (guest_args(st, a, 7) != 0)
		return -EFAULT;
	void* stream = stream_of(a[0]);
	const void* data = (const void*)(uintptr_t)a[1];
	const size_t nbytes = a[2];
	void* free_cb = NULL;
	if (a[3] != 0 && (free_cb = emu_hostlib32_host_callback(&emu_hl_lib_pulse, "pa_free_cb_t", a[3])) == NULL)
		return -EFAULT;
	const int64_t offset = (int64_t)((uint64_t)a[4] | (uint64_t)a[5] << 32);

	struct loan* l = take_loan(stream, LOAN_WRITE);
	if (l != NULL && a[1] >= l->guest && (uint64_t)a[1] - l->guest + nbytes <= l->size) {
		// data in the lent buffer: into the library's, where it is expected
		const size_t at = a[1] - l->guest;
		if (nbytes != 0 && emu_copy_from_guest((uint8_t*)l->host + at, (const void*)(uintptr_t)a[1], nbytes) != 0) {
			end_loan(l);
			return -EFAULT;
		}
		data = (const uint8_t*)l->host + at;
	}
	st->eax = (uint32_t)((int (*)(void*, const void*, size_t, void*, int64_t, uint32_t))host_fn)(stream, data, nbytes,
		free_cb, offset, a[6]);
	// a write ends a pa_stream_begin_write either way
	end_loan(l);
	return 0;
}

// int pa_stream_peek(pa_stream*, const void** data, size_t* nbytes)
static int thunk_peek(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[3];
	if (guest_args(st, a, 3) != 0)
		return -EFAULT;
	void* stream = stream_of(a[0]);
	const void* data = NULL;
	size_t nbytes = 0;
	const int r = ((int (*)(void*, const void**, size_t*))host_fn)(stream, &data, &nbytes);
	st->eax = (uint32_t)r;
	if (r != 0)
		return 0;
	uint32_t guest = (uint32_t)(uintptr_t)data;
	if ((uintptr_t)data >= EMU_GUEST32_TOP) {
		guest = lend(stream, LOAN_PEEK, (void*)data, nbytes, true);
		if (guest == 0) {
			st->eax = (uint32_t)-1;
			return 0;
		}
	}
	const uint32_t gn = (uint32_t)nbytes;
	if ((a[1] != 0 && emu_copy_to_guest((void*)(uintptr_t)a[1], &guest, 4) != 0) ||
	    (a[2] != 0 && emu_copy_to_guest((void*)(uintptr_t)a[2], &gn, 4) != 0))
		return -EFAULT;
	return 0;
}

// int pa_stream_drop(pa_stream*)
static int thunk_drop(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[1];
	if (guest_args(st, a, 1) != 0)
		return -EFAULT;
	void* stream = stream_of(a[0]);
	end_loan(take_loan(stream, LOAN_PEEK));
	st->eax = (uint32_t)((int (*)(void*))host_fn)(stream);
	return 0;
}

void emu_hostlib32_pulse_fork_lock(void)
{
	pthread_mutex_lock(&g_lock);
}

void emu_hostlib32_pulse_fork_unlock(bool is_child)
{
	if (is_child)
		pthread_mutex_init(&g_lock, NULL);
	else
		pthread_mutex_unlock(&g_lock);
}

// Sorted by name
const struct emu_dlsym32_thunk emu_hostlib32_pulse_thunks[] = {
	{ "pa_stream_begin_write", thunk_begin_write, true },
	{ "pa_stream_cancel_write", thunk_cancel_write, true },
	{ "pa_stream_drop", thunk_drop, true },
	{ "pa_stream_peek", thunk_peek, true },
	{ "pa_stream_write", thunk_write, true },
	{ NULL, NULL, false },
};
