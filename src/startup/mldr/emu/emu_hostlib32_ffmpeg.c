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

// FFmpeg functions whose types do not say what they take, for in-process i386 code:
// - av_freep(void* ptr) takes the address of a pointer: it frees what that pointer points to and clears it.
// - av_samples_alloc(uint8_t** audio_data, ...) fills one pointer per plane of the sample format: one for an
//   interleaved format, one per channel for a planar one.

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_hostlib32.h"
#include "emu_dlsym32.h"
#include "emu_guest_alloc32.h"
#include "emu_x11_thunks.h"
#include <dlfcn.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>

extern const struct emu_hl_library emu_hl_lib_ffmpeg;

// AV_NUM_DATA_POINTERS is 8, but a planar format has a plane per channel
#define MAX_PLANES 64

static int guest_args(const struct emu_i386_state* st, uint32_t* w, size_t n)
{
	const uint64_t at = (uint64_t)st->esp + 4u;
	return at + 4u * n > EMU_GUEST32_TOP || emu_copy_from_guest(w, (const void*)(uintptr_t)at, 4u * n) ? -EFAULT : 0;
}

// void av_freep(void* ptr)
static int thunk_freep(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[1];
	if (guest_args(st, a, 1) != 0)
		return -EFAULT;
	st->eax = 0;
	if (a[0] == 0)
		return 0;
	void* field = emu_hostlib32_host_of(&emu_hl_lib_ffmpeg, a[0]);
	if (field != (void*)(uintptr_t)a[0]) {
		// a pointer in a guest copy of a host struct: the host's own pointer is freed and cleared
		((void (*)(void*))host_fn)(field);
	} else {
		uint32_t p;
		if (emu_copy_from_guest(&p, (const void*)(uintptr_t)a[0], 4) != 0)
			return -EFAULT;
		void* host = p ? emu_hostlib32_host_of(&emu_hl_lib_ffmpeg, p) : NULL;
		((void (*)(void*))host_fn)(&host);
	}
	const uint32_t zero = 0;
	return emu_copy_to_guest((void*)(uintptr_t)a[0], &zero, 4) != 0 ? -EFAULT : 0;
}

// Another function of the library `fn` is in, or of one it loaded
static void* sibling(const void* fn, const char* name)
{
	Dl_info info;
	if (dladdr(fn, &info) == 0 || info.dli_fname == NULL)
		return NULL;
	void* handle = dlopen(info.dli_fname, RTLD_LAZY | RTLD_NOLOAD);
	if (handle == NULL)
		return NULL;
	void* sym = dlsym(handle, name);
	dlclose(handle);
	return sym;
}

// int av_samples_alloc(uint8_t** audio_data, int* linesize, int nb_channels, int nb_samples,
//     enum AVSampleFormat sample_fmt, int align)
static int thunk_samples_alloc(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[6];
	if (guest_args(st, a, 6) != 0)
		return -EFAULT;
	int (*is_planar)(int) = (int (*)(int))sibling(host_fn, "av_sample_fmt_is_planar");
	if (is_planar == NULL)
		return -ENOSYS;
	const int channels = (int)a[2];
	const int planes = is_planar((int)a[4]) ? channels : 1;
	if (planes < 0 || planes > MAX_PLANES) {
		st->eax = (uint32_t)-EINVAL; // AVERROR(EINVAL)
		return 0;
	}
	uint8_t* data[MAX_PLANES] = { NULL };
	int linesize = 0;
	const int r = ((int (*)(uint8_t**, int*, int, int, int, int))host_fn)(data, a[1] ? &linesize : NULL, channels,
		(int)a[3], (int)a[4], (int)a[5]);
	st->eax = (uint32_t)r;
	if (r < 0)
		return 0;
	uint32_t guest[MAX_PLANES];
	for (int i = 0; i < planes; i++) {
		if ((uintptr_t)data[i] >= EMU_GUEST32_TOP)
			return -EFAULT; // the host heap is below 4 GiB
		guest[i] = (uint32_t)(uintptr_t)data[i];
	}
	if ((a[0] != 0 && planes > 0 && emu_copy_to_guest((void*)(uintptr_t)a[0], guest, 4u * planes) != 0) ||
	    (a[1] != 0 && emu_copy_to_guest((void*)(uintptr_t)a[1], &linesize, 4) != 0))
		return -EFAULT;
	return 0;
}

// Sorted by name
const struct emu_dlsym32_thunk emu_hostlib32_ffmpeg_thunks[] = {
	{ "av_freep", thunk_freep, true },
	{ "av_samples_alloc", thunk_samples_alloc, true },
	{ NULL, NULL, false },
};
