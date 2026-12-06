/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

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

// Buffer object mappings for the 32-bit guests. The host's GL maps a buffer wherever its driver likes, often above
// 4 GiB, where the guest cannot address it. Such a mapping is given to the guest as a copy in its address space: the
// copy holds the buffer's contents when the mapping can be read, and what the guest wrote reaches the buffer when it
// flushes a range (GL_MAP_FLUSH_EXPLICIT_BIT) or unmaps the buffer, which is when the specification makes the writes
// of a mapping that is not persistent visible to GL. A persistent mapping (GL_MAP_PERSISTENT_BIT) gets a copy as well,
// so its writes reach GL only at those points too. A mapping the guest can address is given as it is.
//
// The data is not converted between byte orders: a buffer's contents have no type until GL uses them.

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_dlsym32.h"
#include "emu_bridge.h"
#include "emu_guest_alloc32.h"
#include "emu_hostlib32.h"
#include "emu_x11_thunks.h"
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

// GL enumerants, from the OpenGL specification
#define GL_READ_ONLY 0x88B8
#define GL_WRITE_ONLY 0x88B9
#define GL_READ_WRITE 0x88BA
#define GL_BUFFER_SIZE 0x8764
#define GL_BUFFER_MAP_POINTER 0x88BD
#define GL_MAP_READ_BIT 0x0001
#define GL_MAP_WRITE_BIT 0x0002
#define GL_MAP_FLUSH_EXPLICIT_BIT 0x0010

struct gl_mapping {
	void* host;        // where the host's GL mapped the buffer
	void* copy;        // the guest's copy
	size_t length, mapped_length;
	bool write, explicit_flush;
	struct gl_mapping* next;
};

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static struct gl_mapping* g_mappings;

static struct {
	void (*GetBufferPointerv)(uint32_t, uint32_t, void**);
	void (*GetBufferParameteriv)(uint32_t, uint32_t, int32_t*);
	void (*GetBufferParameteri64v)(uint32_t, uint32_t, int64_t*);
} gl;

static void* host_gl_symbol(const char* name)
{
	static const char* const libs[] = { "libGL.so.1", "libOpenGL.so.0", "libGLESv2.so.2" };
	for (size_t i = 0; i < sizeof(libs) / sizeof(libs[0]); i++) {
		void* h = dlopen(libs[i], RTLD_LAZY | RTLD_NOLOAD);
		void* f = h ? dlsym(h, name) : NULL;
		if (h)
			dlclose(h);
		if (f)
			return f;
	}
	void* (*get_proc)(const char*) = NULL;
	void* egl = dlopen("libEGL.so.1", RTLD_LAZY | RTLD_NOLOAD);
	if (egl) {
		get_proc = (void* (*)(const char*))dlsym(egl, "eglGetProcAddress");
		dlclose(egl);
	}
	return get_proc ? get_proc(name) : NULL;
}

static void resolve_gl(void)
{
	gl.GetBufferPointerv = (__typeof__(gl.GetBufferPointerv))host_gl_symbol("glGetBufferPointerv");
	gl.GetBufferParameteriv = (__typeof__(gl.GetBufferParameteriv))host_gl_symbol("glGetBufferParameteriv");
	gl.GetBufferParameteri64v = (__typeof__(gl.GetBufferParameteri64v))host_gl_symbol("glGetBufferParameteri64v");
}

static bool have_gl(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, resolve_gl);
	return gl.GetBufferPointerv != NULL;
}

static int frame(const struct emu_i386_state* st, uint32_t* w, size_t n)
{
	const uint64_t at = (uint64_t)st->esp + 4u;
	return at + 4u * n > EMU_GUEST32_TOP || emu_copy_from_guest(w, (const void*)(uintptr_t)at, 4u * n) ? -EFAULT : 0;
}

// The mapping of the buffer bound to `target`, as the host's GL has it
static void* bound_mapping(uint32_t target)
{
	void* p = NULL;
	if (have_gl())
		gl.GetBufferPointerv(target, GL_BUFFER_MAP_POINTER, &p);
	return p;
}

static struct gl_mapping** find_locked(void* host)
{
	for (struct gl_mapping** m = &g_mappings; *m; m = &(*m)->next)
		if ((*m)->host == host)
			return m;
	return NULL;
}

// The guest's address of a host mapping of `length` bytes: the mapping itself, or a copy of it
static uint32_t give_mapping(const char* name, void* host, size_t length, bool read, bool write, bool explicit_flush)
{
	if (host == NULL)
		return 0;
	if ((uintptr_t)host + length <= EMU_GUEST32_TOP)
		return (uint32_t)(uintptr_t)host;
	const size_t page = (size_t)sysconf(_SC_PAGESIZE);
	const size_t mapped_length = length ? (length + page - 1) & ~(page - 1) : page;
	void* copy = emu_guest32_host_mmap(NULL, mapped_length, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	struct gl_mapping* m = malloc(sizeof(*m));
	if (copy == MAP_FAILED || (uintptr_t)copy + mapped_length > EMU_GUEST32_TOP || m == NULL) {
		dprintf(2, "[mldr/emu32] %s: no room for a copy of a %zu byte mapping below 4 GiB\n", name, length);
		if (copy != MAP_FAILED)
			emu_guest32_host_munmap(copy, mapped_length);
		free(m);
		return 0;
	}
	if (read)
		memcpy(copy, host, length);
	*m = (struct gl_mapping){ .host = host, .copy = copy, .length = length, .mapped_length = mapped_length,
		.write = write, .explicit_flush = explicit_flush };
	pthread_mutex_lock(&g_lock);
	m->next = g_mappings;
	g_mappings = m;
	pthread_mutex_unlock(&g_lock);
	return (uint32_t)(uintptr_t)copy;
}

static size_t buffer_size(uint32_t target)
{
	if (gl.GetBufferParameteri64v) {
		int64_t size = 0;
		gl.GetBufferParameteri64v(target, GL_BUFFER_SIZE, &size);
		return size > 0 ? (size_t)size : 0;
	}
	int32_t size = 0;
	if (gl.GetBufferParameteriv)
		gl.GetBufferParameteriv(target, GL_BUFFER_SIZE, &size);
	return size > 0 ? (size_t)size : 0;
}

// glMapBuffer(target, access) and glMapBufferARB
static int thunk_map_buffer(struct emu_i386_state* st, void* fn)
{
	uint32_t w[2];
	if (frame(st, w, 2) != 0)
		return -EFAULT;
	void* host = ((void* (*)(uint32_t, uint32_t))fn)(w[0], w[1]);
	const size_t length = host && have_gl() ? buffer_size(w[0]) : 0;
	st->eax = give_mapping("glMapBuffer", host, length, w[1] != GL_WRITE_ONLY, w[1] != GL_READ_ONLY, false);
	return 0;
}

// glMapBufferRange(target, offset, length, access)
static int thunk_map_buffer_range(struct emu_i386_state* st, void* fn)
{
	uint32_t w[4];
	if (frame(st, w, 4) != 0)
		return -EFAULT;
	// GLintptr and GLsizeiptr are signed
	void* host = ((void* (*)(uint32_t, intptr_t, intptr_t, uint32_t))fn)(w[0], (int32_t)w[1], (int32_t)w[2], w[3]);
	st->eax = give_mapping("glMapBufferRange", host, (size_t)w[2], (w[3] & GL_MAP_READ_BIT) != 0,
		(w[3] & GL_MAP_WRITE_BIT) != 0, (w[3] & GL_MAP_FLUSH_EXPLICIT_BIT) != 0);
	return 0;
}

// glUnmapBuffer(target) and glUnmapBufferARB
static int thunk_unmap_buffer(struct emu_i386_state* st, void* fn)
{
	uint32_t w[1];
	if (frame(st, w, 1) != 0)
		return -EFAULT;
	void* host = bound_mapping(w[0]);
	struct gl_mapping* m = NULL;
	if (host) {
		pthread_mutex_lock(&g_lock);
		struct gl_mapping** at = find_locked(host);
		if (at) {
			m = *at;
			*at = m->next;
		}
		pthread_mutex_unlock(&g_lock);
	}
	if (m && m->write && !m->explicit_flush)
		memcpy(m->host, m->copy, m->length);
	st->eax = ((uint8_t (*)(uint32_t))fn)(w[0]);
	if (m) {
		emu_guest32_host_munmap(m->copy, m->mapped_length);
		free(m);
	}
	return 0;
}

// glFlushMappedBufferRange(target, offset, length): the offset is into the mapped range
static int thunk_flush_mapped_buffer_range(struct emu_i386_state* st, void* fn)
{
	uint32_t w[3];
	if (frame(st, w, 3) != 0)
		return -EFAULT;
	void* host = bound_mapping(w[0]);
	if (host) {
		pthread_mutex_lock(&g_lock);
		struct gl_mapping** at = find_locked(host);
		const int32_t offset = (int32_t)w[1], length = (int32_t)w[2];
		if (at && offset >= 0 && length > 0 && (size_t)offset + (size_t)length <= (*at)->length)
			memcpy((uint8_t*)(*at)->host + offset, (uint8_t*)(*at)->copy + offset, (size_t)length);
		pthread_mutex_unlock(&g_lock);
	}
	((void (*)(uint32_t, intptr_t, intptr_t))fn)(w[0], (int32_t)w[1], (int32_t)w[2]);
	st->eax = 0;
	return 0;
}

// glGetBufferPointerv(target, pname, params) and glGetBufferPointervARB: the guest's copy of a mapping
static int thunk_get_buffer_pointerv(struct emu_i386_state* st, void* fn)
{
	uint32_t w[3];
	if (frame(st, w, 3) != 0)
		return -EFAULT;
	void* value = NULL;
	((void (*)(uint32_t, uint32_t, void**))fn)(w[0], w[1], w[2] ? &value : NULL);
	st->eax = 0;
	if (w[2] == 0)
		return 0;
	uint32_t guest = (uint32_t)(uintptr_t)value;
	if ((uintptr_t)value >= EMU_GUEST32_TOP) {
		pthread_mutex_lock(&g_lock);
		struct gl_mapping** at = find_locked(value);
		guest = at ? (uint32_t)(uintptr_t)(*at)->copy : 0;
		pthread_mutex_unlock(&g_lock);
	}
	emu_hostlib32_store32((void*)(uintptr_t)w[2], guest);
	return 0;
}

// Sorted by name
static const struct emu_dlsym32_thunk g_thunks[] = {
	{ "glFlushMappedBufferRange", thunk_flush_mapped_buffer_range, true },
	{ "glGetBufferPointerv", thunk_get_buffer_pointerv, true },
	{ "glGetBufferPointervARB", thunk_get_buffer_pointerv, true },
	{ "glMapBuffer", thunk_map_buffer, true },
	{ "glMapBufferARB", thunk_map_buffer, true },
	{ "glMapBufferRange", thunk_map_buffer_range, true },
	{ "glUnmapBuffer", thunk_unmap_buffer, true },
	{ "glUnmapBufferARB", thunk_unmap_buffer, true },
};

static int cmp_thunk(const void* key, const void* elem)
{
	return strcmp((const char*)key, ((const struct emu_dlsym32_thunk*)elem)->name);
}

const struct emu_dlsym32_thunk* emu_dlsym32_gl_map_thunk_find(const char* name)
{
	if (name == NULL)
		return NULL;
	return bsearch(name, g_thunks, sizeof(g_thunks) / sizeof(g_thunks[0]), sizeof(g_thunks[0]), cmp_thunk);
}
