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

// The GL functions of the signature table (emu_dlsym32_gl_sigs.c) for a big-endian guest (ppc), whose data is in the
// other byte order than the host's GL takes.
//
// - Arrays of typed elements (glColor4fv, glUniformMatrix4fv, glGenTextures, glGetIntegerv, ...) are converted into a
//   host copy, and what the function writes is converted back. emu_dlsym32_gl_be_gen.py describes them from the GL
//   headers (emu_dlsym32_gl_be.inc). A query's length depends on its parameter name: it is called twice, over two
//   different fills, and the elements either call changed are the ones it wrote.
// - Pixel data is converted by GL itself: around a pixel transfer the bridge inverts GL_PACK_SWAP_BYTES and
//   GL_UNPACK_SWAP_BYTES, which swap the bytes of each multi-byte component (and of each packed pixel) as the
//   specification describes. Bytes, bitmaps and compressed data are left as they are, as they must be.
// - Client-side vertex arrays are read by GL only when it draws: the draw calls convert the range of each enabled array
//   the draw reads into a host copy, point GL at it for the draw, and point it back at the guest's memory after, so
//   GL's state (and what glGetPointerv returns) stays the guest's own. glArrayElement reads the arrays between
//   glBegin and glEnd, so the bridge gives the element's converted values to the immediate mode calls itself.
// - Feedback and selection buffers are filled by GL while it renders: glRenderMode converts them when it ends the
//   mode, which is when the specification makes their contents defined.
//
// - Vertex and index data in buffer objects has no type until it is used, so it is stored as the guest wrote it
//   (glBufferData, glBufferSubData) and converted when a draw reads it: the draw reads back the range of each buffer
//   it uses (the vertices an array takes, the indices of glDrawElements), converts the elements by the type of the
//   array or of the indices into a temporary buffer, points GL at that for the draw and restores the binding after.
//
// Not converted: data read through glMapBuffer and uniform, shader storage and texture buffers, which are never typed
// by a draw (a program that maps a buffer sees, and writes, the bytes GL keeps), and the buffers of the multi draws.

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

// What a pointer argument points to (emu_dlsym32_gl_be.inc)
enum {
	GL_BE_PASS,   // bytes, or data GL converts or does not interpret: passed as it is
	GL_BE_CONST,  // b elements
	GL_BE_ARG,    // (argument a) * b elements
	GL_BE_UPTO,   // a parameter: as many of the first b elements as are readable
	GL_BE_QUERY,  // what a query writes
	GL_BE_MAP1,   // the control points of glMap1: stride * order
	GL_BE_MAP2,   // of glMap2: the larger of ustride * uorder and vstride * vorder
};
enum { GL_BE_IN, GL_BE_OUT, GL_BE_INOUT };

struct gl_be_ptr {
	uint8_t arg;   // 0-based, among the arguments of the signature
	uint8_t rule;
	uint8_t size;  // of an element: the unit whose bytes are swapped
	uint8_t dir;
	uint8_t a;
	uint16_t b;
};

#define GL_BE_MAX_ARGS 16
// the elements a query can write (glGetIntegerv of GL_COMPRESSED_TEXTURE_FORMATS has the most)
#define GL_BE_QUERY_MAX 1024

// GL enumerants, from the OpenGL specification
#define GL_PACK_SWAP_BYTES 0x0D00
#define GL_UNPACK_SWAP_BYTES 0x0CF0
#define GL_FEEDBACK 0x1C01
#define GL_SELECT 0x1C02
#define GL_RENDER_MODE 0x0C40
#define GL_FEEDBACK_BUFFER_POINTER 0x0DF0
#define GL_SELECTION_BUFFER_POINTER 0x0DF3
#define GL_BYTE 0x1400
#define GL_UNSIGNED_BYTE 0x1401
#define GL_SHORT 0x1402
#define GL_UNSIGNED_SHORT 0x1403
#define GL_INT 0x1404
#define GL_UNSIGNED_INT 0x1405
#define GL_FLOAT 0x1406
#define GL_2_BYTES 0x1407
#define GL_3_BYTES 0x1408
#define GL_4_BYTES 0x1409
#define GL_DOUBLE 0x140A
#define GL_HALF_FLOAT 0x140B
#define GL_FIXED 0x140C
#define GL_INT_2_10_10_10_REV 0x8D9F
#define GL_UNSIGNED_INT_2_10_10_10_REV 0x8368
#define GL_UNSIGNED_INT_10F_11F_11F_REV 0x8C3B
#define GL_BGRA 0x80E1
#define GL_VERTEX_ARRAY 0x8074
#define GL_NORMAL_ARRAY 0x8075
#define GL_COLOR_ARRAY 0x8076
#define GL_INDEX_ARRAY 0x8077
#define GL_EDGE_FLAG_ARRAY 0x8079
#define GL_EDGE_FLAG_ARRAY_STRIDE 0x808C
#define GL_EDGE_FLAG_ARRAY_POINTER 0x8093
#define GL_EDGE_FLAG_ARRAY_BUFFER_BINDING 0x889B
#define GL_TEXTURE_COORD_ARRAY 0x8078
#define GL_FOG_COORD_ARRAY 0x8457
#define GL_SECONDARY_COLOR_ARRAY 0x845E
#define GL_VERTEX_ARRAY_SIZE 0x807A
#define GL_VERTEX_ARRAY_TYPE 0x807B
#define GL_VERTEX_ARRAY_STRIDE 0x807C
#define GL_NORMAL_ARRAY_TYPE 0x807E
#define GL_NORMAL_ARRAY_STRIDE 0x807F
#define GL_COLOR_ARRAY_SIZE 0x8081
#define GL_COLOR_ARRAY_TYPE 0x8082
#define GL_COLOR_ARRAY_STRIDE 0x8083
#define GL_INDEX_ARRAY_TYPE 0x8085
#define GL_INDEX_ARRAY_STRIDE 0x8086
#define GL_TEXTURE_COORD_ARRAY_SIZE 0x8088
#define GL_TEXTURE_COORD_ARRAY_TYPE 0x8089
#define GL_TEXTURE_COORD_ARRAY_STRIDE 0x808A
#define GL_FOG_COORD_ARRAY_TYPE 0x8454
#define GL_FOG_COORD_ARRAY_STRIDE 0x8455
#define GL_SECONDARY_COLOR_ARRAY_SIZE 0x845A
#define GL_SECONDARY_COLOR_ARRAY_TYPE 0x845B
#define GL_SECONDARY_COLOR_ARRAY_STRIDE 0x845C
#define GL_VERTEX_ARRAY_POINTER 0x808E
#define GL_NORMAL_ARRAY_POINTER 0x808F
#define GL_COLOR_ARRAY_POINTER 0x8090
#define GL_INDEX_ARRAY_POINTER 0x8091
#define GL_TEXTURE_COORD_ARRAY_POINTER 0x8092
#define GL_FOG_COORD_ARRAY_POINTER 0x8456
#define GL_SECONDARY_COLOR_ARRAY_POINTER 0x845D
#define GL_VERTEX_ARRAY_BUFFER_BINDING 0x8896
#define GL_NORMAL_ARRAY_BUFFER_BINDING 0x8897
#define GL_COLOR_ARRAY_BUFFER_BINDING 0x8898
#define GL_INDEX_ARRAY_BUFFER_BINDING 0x8899
#define GL_TEXTURE_COORD_ARRAY_BUFFER_BINDING 0x889A
#define GL_SECONDARY_COLOR_ARRAY_BUFFER_BINDING 0x889C
#define GL_FOG_COORD_ARRAY_BUFFER_BINDING 0x889D
#define GL_ARRAY_BUFFER 0x8892
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#define GL_STREAM_DRAW 0x88E0
#define GL_ARRAY_BUFFER_BINDING 0x8894
#define GL_ELEMENT_ARRAY_BUFFER_BINDING 0x8895
#define GL_CLIENT_ACTIVE_TEXTURE 0x84E1
#define GL_TEXTURE0 0x84C0
#define GL_MAX_TEXTURE_COORDS 0x8871
#define GL_MAX_VERTEX_ATTRIBS 0x8869
#define GL_VERTEX_ATTRIB_ARRAY_ENABLED 0x8622
#define GL_VERTEX_ATTRIB_ARRAY_SIZE 0x8623
#define GL_VERTEX_ATTRIB_ARRAY_STRIDE 0x8624
#define GL_VERTEX_ATTRIB_ARRAY_TYPE 0x8625
#define GL_VERTEX_ATTRIB_ARRAY_NORMALIZED 0x886A
#define GL_VERTEX_ATTRIB_ARRAY_POINTER 0x8645
#define GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING 0x889F
#define GL_VERTEX_ATTRIB_ARRAY_INTEGER 0x88FD
#define GL_VERTEX_ATTRIB_ARRAY_DIVISOR 0x88FE
#define GL_NO_ERROR 0

#pragma mark - The host's GL

// The host functions the conversions call besides the one the guest called, from the libraries the GL wrappers loaded
static struct {
	pthread_once_t once;
	void (*PixelStorei)(uint32_t, int32_t);
	void (*GetIntegerv)(uint32_t, int32_t*);
	void (*GetPointerv)(uint32_t, void**);
	uint8_t (*IsEnabled)(uint32_t);
	void (*ClientActiveTexture)(uint32_t);
	void (*BindBuffer)(uint32_t, uint32_t);
	void (*GenBuffers)(int32_t, uint32_t*);
	void (*DeleteBuffers)(int32_t, const uint32_t*);
	void (*BufferData)(uint32_t, intptr_t, const void*, uint32_t);
	void (*BufferSubData)(uint32_t, intptr_t, intptr_t, const void*);
	void (*GetBufferSubData)(uint32_t, intptr_t, intptr_t, void*);
	void (*VertexPointer)(int32_t, uint32_t, int32_t, const void*);
	void (*NormalPointer)(uint32_t, int32_t, const void*);
	void (*ColorPointer)(int32_t, uint32_t, int32_t, const void*);
	void (*IndexPointer)(uint32_t, int32_t, const void*);
	void (*TexCoordPointer)(int32_t, uint32_t, int32_t, const void*);
	void (*FogCoordPointer)(uint32_t, int32_t, const void*);
	void (*SecondaryColorPointer)(int32_t, uint32_t, int32_t, const void*);
	void (*GetVertexAttribiv)(uint32_t, uint32_t, int32_t*);
	void (*GetVertexAttribPointerv)(uint32_t, uint32_t, void**);
	void (*VertexAttribPointer)(uint32_t, int32_t, uint32_t, uint8_t, int32_t, const void*);
	void (*VertexAttribIPointer)(uint32_t, int32_t, uint32_t, int32_t, const void*);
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
	// a function of a later GL version than the library exports, which the context's driver has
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
#define R(f) gl.f = (__typeof__(gl.f))host_gl_symbol("gl" #f)
	R(PixelStorei); R(GetIntegerv); R(GetPointerv); R(IsEnabled); R(ClientActiveTexture); R(BindBuffer);
	R(GenBuffers); R(DeleteBuffers); R(BufferData); R(BufferSubData); R(GetBufferSubData);
	R(VertexPointer); R(NormalPointer); R(ColorPointer); R(IndexPointer); R(TexCoordPointer); R(FogCoordPointer);
	R(SecondaryColorPointer); R(GetVertexAttribiv); R(GetVertexAttribPointerv); R(VertexAttribPointer);
	R(VertexAttribIPointer);
#undef R
}

static bool have_gl(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, resolve_gl);
	return gl.PixelStorei && gl.GetIntegerv && gl.GetPointerv && gl.IsEnabled;
}

static int32_t get_int(uint32_t pname)
{
	int32_t v = 0;
	gl.GetIntegerv(pname, &v);
	return v;
}

#pragma mark - Guest memory

static void swap_elements(void* data, size_t size, size_t n)
{
	uint8_t* p = data;
	switch (size) {
	case 2:
		for (size_t i = 0; i < n; i++) {
			uint16_t v; memcpy(&v, p + 2 * i, 2); v = __builtin_bswap16(v); memcpy(p + 2 * i, &v, 2);
		}
		break;
	case 4:
		for (size_t i = 0; i < n; i++) {
			uint32_t v; memcpy(&v, p + 4 * i, 4); v = __builtin_bswap32(v); memcpy(p + 4 * i, &v, 4);
		}
		break;
	case 8:
		for (size_t i = 0; i < n; i++) {
			uint64_t v; memcpy(&v, p + 8 * i, 8); v = __builtin_bswap64(v); memcpy(p + 8 * i, &v, 8);
		}
		break;
	default:
		break;
	}
}

// How many elements of `size` bytes from guest address `addr` are readable, up to `max` (at least 1)
static uint32_t readable_elements(uint32_t addr, uint32_t size, uint32_t max)
{
	const uint64_t end = (uint64_t)addr + (uint64_t)size * max;
	uint64_t ok = addr;
	char probe;
	while (ok < end && ok < EMU_GUEST32_TOP && emu_copy_from_guest(&probe, (const void*)(uintptr_t)ok, 1) == 0)
		ok = (ok | 4095u) + 1;
	if (ok > end)
		ok = end;
	const uint32_t n = (uint32_t)((ok - addr) / size);
	return n ? n : 1;
}

// The 32-bit words of the arguments of the call (the frame the frontend laid out by the signature), and where each
// argument starts among them
struct gl_be_frame {
	const char* sig;
	uint32_t words[2 * GL_BE_MAX_ARGS];
	uint8_t at[GL_BE_MAX_ARGS];
	size_t nargs;
};

static int read_frame(const struct emu_i386_state* st, const char* sig, struct gl_be_frame* f)
{
	f->sig = sig;
	f->nargs = 0;
	size_t nwords = 0;
	for (const char* p = sig + 2; *p; p++) {
		if (f->nargs >= GL_BE_MAX_ARGS)
			return -EINVAL;
		f->at[f->nargs++] = (uint8_t)nwords;
		nwords += (*p == 'q' || *p == 'd') ? 2 : 1;
	}
	const uint64_t base = (uint64_t)st->esp + 4u;
	if (nwords && (base + 4u * nwords > EMU_GUEST32_TOP ||
	    emu_copy_from_guest(f->words, (const void*)(uintptr_t)base, 4u * nwords) != 0))
		return -EFAULT;
	return 0;
}

static uint32_t arg_word(const struct gl_be_frame* f, size_t arg)
{
	return arg < f->nargs ? f->words[f->at[arg]] : 0;
}

static float arg_float(const struct gl_be_frame* f, size_t arg)
{
	const uint32_t w = arg_word(f, arg);
	float v;
	memcpy(&v, &w, sizeof(v));
	return v;
}

#pragma mark - Typed arrays

struct gl_be_buf {
	uint32_t guest;
	void* host;      // passed to the host function (for a query: the first fill)
	void* second;    // a query's second fill
	size_t size, n;  // element size and count
	const struct gl_be_ptr* p;
};

static size_t spec_count(const struct gl_be_ptr* p, const struct gl_be_frame* f, uint32_t guest)
{
	switch (p->rule) {
	case GL_BE_CONST:
		return p->b;
	case GL_BE_ARG: {
		const int32_t n = (int32_t)arg_word(f, p->a);
		return n > 0 ? (size_t)n * p->b : 0;
	}
	case GL_BE_UPTO:
		return readable_elements(guest, p->size, p->b);
	case GL_BE_QUERY:
		return GL_BE_QUERY_MAX;
	case GL_BE_MAP1: {
		// glMap1(target, u1, u2, stride, order, points): the strides count elements
		const int32_t stride = (int32_t)arg_word(f, 3), order = (int32_t)arg_word(f, 4);
		return stride > 0 && order > 0 ? (size_t)stride * (size_t)order : 0;
	}
	case GL_BE_MAP2: {
		// glMap2(target, u1, u2, ustride, uorder, v1, v2, vstride, vorder, points)
		const int64_t u = (int64_t)(int32_t)arg_word(f, 3) * (int32_t)arg_word(f, 4);
		const int64_t v = (int64_t)(int32_t)arg_word(f, 7) * (int32_t)arg_word(f, 8);
		const int64_t n = u > v ? u : v;
		return n > 0 ? (size_t)n : 0;
	}
	default:
		return 0;
	}
}

// Calls fn with the typed arrays of `spec` converted. host_ptrs may already hold pointers a special thunk prepared.
static int call_converted(const char* name, const char* sig, const struct gl_be_ptr* spec, size_t nspec,
	struct emu_i386_state* st, void* fn, struct gl_be_frame* f, void** host_ptrs)
{
	struct gl_be_buf bufs[8];
	size_t nbufs = 0;
	bool query = false;
	int rc = 0;
	for (size_t i = 0; i < nspec && rc == 0; i++) {
		const struct gl_be_ptr* p = &spec[i];
		const uint32_t guest = arg_word(f, p->arg);
		if (p->rule == GL_BE_PASS || p->size < 2 || guest == 0 || p->arg >= f->nargs || nbufs == 8)
			continue;
		const size_t n = spec_count(p, f, guest);
		if (n == 0)
			continue;
		struct gl_be_buf* b = &bufs[nbufs];
		b->guest = guest; b->size = p->size; b->n = n; b->p = p; b->second = NULL;
		b->host = calloc(n, p->size);
		if (b->host == NULL) {
			rc = -ENOMEM;
			break;
		}
		nbufs++;
		if (p->rule == GL_BE_QUERY) {
			b->second = malloc(n * p->size);
			if (b->second == NULL) {
				rc = -ENOMEM;
				break;
			}
			memset(b->host, 0xa5, n * p->size);
			memset(b->second, 0x5a, n * p->size);
			query = true;
		} else if (p->dir != GL_BE_OUT) {
			if (emu_copy_from_guest(b->host, (const void*)(uintptr_t)guest, n * p->size) != 0) {
				rc = -EFAULT;
				break;
			}
			swap_elements(b->host, p->size, n);
		}
		host_ptrs[p->arg] = b->host;
	}
	if (rc == 0)
		rc = emu_dlsym32_marshal_call_ptrs(fn, name, sig, st, NULL, host_ptrs);
	if (rc == 0 && query) {
		// a query only reads state: the second call writes what the first did, over another fill
		const struct emu_i386_state first = *st;
		for (size_t i = 0; i < nbufs; i++)
			if (bufs[i].second)
				host_ptrs[bufs[i].p->arg] = bufs[i].second;
		rc = emu_dlsym32_marshal_call_ptrs(fn, name, sig, st, NULL, host_ptrs);
		*st = first;
	}
	for (size_t i = 0; i < nbufs && rc == 0; i++) {
		struct gl_be_buf* b = &bufs[i];
		size_t n = b->n;
		if (b->p->rule == GL_BE_QUERY) {
			// the elements either fill no longer holds were written
			const uint8_t* x = b->host;
			const uint8_t* y = b->second;
			size_t written = 0;
			for (size_t e = 0; e < b->n; e++) {
				for (size_t k = 0; k < b->size; k++) {
					if (x[e * b->size + k] != 0xa5 || y[e * b->size + k] != 0x5a) {
						written = e + 1;
						break;
					}
				}
			}
			n = written;
		} else if (b->p->dir == GL_BE_IN) {
			continue;
		}
		if (n == 0)
			continue;
		swap_elements(b->host, b->size, n);
		if (emu_copy_to_guest((void*)(uintptr_t)b->guest, b->host, n * b->size) != 0)
			rc = -EFAULT;
	}
	for (size_t i = 0; i < nbufs; i++) {
		free(bufs[i].host);
		free(bufs[i].second);
	}
	return rc;
}

// The pixel transfers of the call see the swap state the guest did not set: GL then swaps the bytes of each component
// (and each packed pixel) between the guest's byte order and its own
struct gl_be_swap {
	bool active;
	int32_t pack, unpack;
};

static struct gl_be_swap swap_begin(void)
{
	struct gl_be_swap s = { 0 };
	if (!have_gl())
		return s;
	s.pack = get_int(GL_PACK_SWAP_BYTES);
	s.unpack = get_int(GL_UNPACK_SWAP_BYTES);
	gl.PixelStorei(GL_PACK_SWAP_BYTES, !s.pack);
	gl.PixelStorei(GL_UNPACK_SWAP_BYTES, !s.unpack);
	s.active = true;
	return s;
}

static void swap_end(const struct gl_be_swap* s)
{
	if (!s->active)
		return;
	gl.PixelStorei(GL_PACK_SWAP_BYTES, s->pack);
	gl.PixelStorei(GL_UNPACK_SWAP_BYTES, s->unpack);
}

static bool has_pixels(const char* name)
{
	static const char* const words[] = { "Image", "Pixels", "ColorTable", "ColorSubTable", "ConvolutionFilter",
		"SeparableFilter", "Histogram", "Minmax", "gluBuild", "gluScale" };
	for (size_t i = 0; i < sizeof(words) / sizeof(words[0]); i++)
		if (strstr(name, words[i]) != NULL && strstr(name, "Compressed") == NULL)
			return true;
	return false;
}

static void arrays_changed(void);

static int be_call(const char* name, const char** sig_cache, const struct gl_be_ptr* spec, size_t nspec,
	struct emu_i386_state* st, void* fn)
{
	if (*sig_cache == NULL)
		*sig_cache = emu_dlsym32_lookup_sig(name);
	const char* sig = *sig_cache;
	if (sig == NULL)
		return -EINVAL;
	struct gl_be_frame f;
	int rc = read_frame(st, sig, &f);
	if (rc != 0)
		return rc;
	void* host_ptrs[GL_BE_MAX_ARGS] = { NULL };
	const bool pixels = has_pixels(name);
	struct gl_be_swap s = { 0 };
	if (pixels)
		s = swap_begin();
	rc = call_converted(name, sig, spec, nspec, st, fn, &f, host_ptrs);
	if (pixels)
		swap_end(&s);
	if (strncmp(name, "glDelete", 8) == 0)
		arrays_changed();
	return rc;
}

// One thunk per function of the generated table
#define GL_BE_P(arg, rule, size, dir, a, b) { arg, GL_BE_##rule, size, GL_BE_##dir, a, b }
#define GL_BE_FN(fname, ...) \
	static const struct gl_be_ptr spec_##fname[] = { __VA_ARGS__ }; \
	static int thunk_##fname(struct emu_i386_state* st, void* fn) \
	{ \
		static const char* sig; \
		return be_call(#fname, &sig, spec_##fname, sizeof(spec_##fname) / sizeof(spec_##fname[0]), st, fn); \
	}
#include "emu_dlsym32_gl_be.inc"
#undef GL_BE_FN

// Set once the program has given GL a client array
static bool g_has_client_arrays;

#pragma mark - Client-side vertex arrays

// The element size of a vertex array type (0: bytes, nothing to swap), and how many elements one component takes
static size_t type_size(uint32_t type)
{
	switch (type) {
	case GL_SHORT: case GL_UNSIGNED_SHORT: case GL_HALF_FLOAT: return 2;
	case GL_INT: case GL_UNSIGNED_INT: case GL_FLOAT: case GL_FIXED:
	case GL_INT_2_10_10_10_REV: case GL_UNSIGNED_INT_2_10_10_10_REV: case GL_UNSIGNED_INT_10F_11F_11F_REV: return 4;
	case GL_DOUBLE: return 8;
	default: return 0;
	}
}

static bool packed_type(uint32_t type)
{
	return type == GL_INT_2_10_10_10_REV || type == GL_UNSIGNED_INT_2_10_10_10_REV ||
		type == GL_UNSIGNED_INT_10F_11F_11F_REV;
}

// One array as GL has it: where its vertices are, and how to put it back
struct gl_be_array {
	int kind;          // 0 vertex, 1 normal, 2 color, 3 index, 4 texture coordinates, 5 fog, 6 secondary color, 7 attribute
	uint32_t unit;     // the texture unit or the attribute index
	int32_t size;      // components (GL_BGRA for 4 bytes in that order)
	uint32_t type;
	int32_t stride;
	int32_t normalized, integer, divisor;
	const uint8_t* guest;   // the pointer, or in a buffer object the offset into it
	uint32_t buffer;        // the buffer object the array is in, or 0
	uint32_t temp;          // the buffer object that holds the converted copy of it
	void* copy;
};

struct gl_be_arrays {
	struct gl_be_array a[64];
	size_t n;
	int32_t restore_buffer;
	int32_t restore_unit;
	bool bytes; // arrays of one-byte elements are listed too
};

static void read_fixed_array(struct gl_be_arrays* out, int kind, uint32_t unit, uint32_t cap, uint32_t binding,
	uint32_t ptr_pname, int32_t size, uint32_t size_pname, uint32_t type_pname, uint32_t stride_pname)
{
	if (out->n >= sizeof(out->a) / sizeof(out->a[0]) || !gl.IsEnabled(cap))
		return;
	struct gl_be_array* a = &out->a[out->n];
	memset(a, 0, sizeof(*a));
	a->buffer = (uint32_t)get_int(binding);
	a->kind = kind;
	a->unit = unit;
	a->size = size_pname ? get_int(size_pname) : size;
	a->type = (uint32_t)get_int(type_pname);
	a->stride = get_int(stride_pname);
	void* p = NULL;
	gl.GetPointerv(ptr_pname, &p);
	a->guest = p;
	if ((a->guest != NULL || a->buffer != 0) && (out->bytes || type_size(a->type) > 1))
		out->n++;
}

// The enabled client-side arrays whose elements have more than one byte (or all of them, with out->bytes)
static void find_arrays(struct gl_be_arrays* out)
{
	out->n = 0;
	read_fixed_array(out, 0, 0, GL_VERTEX_ARRAY, GL_VERTEX_ARRAY_BUFFER_BINDING, GL_VERTEX_ARRAY_POINTER, 0,
		GL_VERTEX_ARRAY_SIZE, GL_VERTEX_ARRAY_TYPE, GL_VERTEX_ARRAY_STRIDE);
	read_fixed_array(out, 1, 0, GL_NORMAL_ARRAY, GL_NORMAL_ARRAY_BUFFER_BINDING, GL_NORMAL_ARRAY_POINTER, 3, 0,
		GL_NORMAL_ARRAY_TYPE, GL_NORMAL_ARRAY_STRIDE);
	read_fixed_array(out, 2, 0, GL_COLOR_ARRAY, GL_COLOR_ARRAY_BUFFER_BINDING, GL_COLOR_ARRAY_POINTER, 0,
		GL_COLOR_ARRAY_SIZE, GL_COLOR_ARRAY_TYPE, GL_COLOR_ARRAY_STRIDE);
	read_fixed_array(out, 3, 0, GL_INDEX_ARRAY, GL_INDEX_ARRAY_BUFFER_BINDING, GL_INDEX_ARRAY_POINTER, 1, 0,
		GL_INDEX_ARRAY_TYPE, GL_INDEX_ARRAY_STRIDE);
	read_fixed_array(out, 5, 0, GL_FOG_COORD_ARRAY, GL_FOG_COORD_ARRAY_BUFFER_BINDING, GL_FOG_COORD_ARRAY_POINTER, 1,
		0, GL_FOG_COORD_ARRAY_TYPE, GL_FOG_COORD_ARRAY_STRIDE);
	read_fixed_array(out, 6, 0, GL_SECONDARY_COLOR_ARRAY, GL_SECONDARY_COLOR_ARRAY_BUFFER_BINDING,
		GL_SECONDARY_COLOR_ARRAY_POINTER, 0, GL_SECONDARY_COLOR_ARRAY_SIZE, GL_SECONDARY_COLOR_ARRAY_TYPE,
		GL_SECONDARY_COLOR_ARRAY_STRIDE);
	if (gl.ClientActiveTexture && gl.TexCoordPointer) {
		out->restore_unit = get_int(GL_CLIENT_ACTIVE_TEXTURE);
		const int32_t units = get_int(GL_MAX_TEXTURE_COORDS);
		for (int32_t u = 0; u < units && u < 32; u++) {
			gl.ClientActiveTexture(GL_TEXTURE0 + (uint32_t)u);
			read_fixed_array(out, 4, (uint32_t)u, GL_TEXTURE_COORD_ARRAY, GL_TEXTURE_COORD_ARRAY_BUFFER_BINDING,
				GL_TEXTURE_COORD_ARRAY_POINTER, 0, GL_TEXTURE_COORD_ARRAY_SIZE, GL_TEXTURE_COORD_ARRAY_TYPE,
				GL_TEXTURE_COORD_ARRAY_STRIDE);
		}
		gl.ClientActiveTexture((uint32_t)out->restore_unit);
	}
	if (gl.GetVertexAttribiv && gl.GetVertexAttribPointerv) {
		const int32_t attribs = get_int(GL_MAX_VERTEX_ATTRIBS);
		for (int32_t i = 0; i < attribs && i < 32 && out->n < sizeof(out->a) / sizeof(out->a[0]); i++) {
			int32_t enabled = 0, binding = 0;
			gl.GetVertexAttribiv((uint32_t)i, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &enabled);
			if (!enabled)
				continue;
			gl.GetVertexAttribiv((uint32_t)i, GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING, &binding);
			struct gl_be_array* a = &out->a[out->n];
			memset(a, 0, sizeof(*a));
			a->buffer = (uint32_t)binding;
			a->kind = 7;
			a->unit = (uint32_t)i;
			int32_t type = 0;
			gl.GetVertexAttribiv((uint32_t)i, GL_VERTEX_ATTRIB_ARRAY_SIZE, &a->size);
			gl.GetVertexAttribiv((uint32_t)i, GL_VERTEX_ATTRIB_ARRAY_TYPE, &type);
			gl.GetVertexAttribiv((uint32_t)i, GL_VERTEX_ATTRIB_ARRAY_STRIDE, &a->stride);
			gl.GetVertexAttribiv((uint32_t)i, GL_VERTEX_ATTRIB_ARRAY_NORMALIZED, &a->normalized);
			gl.GetVertexAttribiv((uint32_t)i, GL_VERTEX_ATTRIB_ARRAY_INTEGER, &a->integer);
			gl.GetVertexAttribiv((uint32_t)i, GL_VERTEX_ATTRIB_ARRAY_DIVISOR, &a->divisor);
			a->type = (uint32_t)type;
			void* p = NULL;
			gl.GetVertexAttribPointerv((uint32_t)i, GL_VERTEX_ATTRIB_ARRAY_POINTER, &p);
			a->guest = p;
			if ((a->guest != NULL || a->buffer != 0) && (out->bytes || type_size(a->type) > 1))
				out->n++;
		}
	}
}

static void set_pointer(const struct gl_be_array* a, const void* p)
{
	switch (a->kind) {
	case 0: gl.VertexPointer(a->size, a->type, a->stride, p); break;
	case 1: gl.NormalPointer(a->type, a->stride, p); break;
	case 2: gl.ColorPointer(a->size, a->type, a->stride, p); break;
	case 3: gl.IndexPointer(a->type, a->stride, p); break;
	case 4:
		gl.ClientActiveTexture(GL_TEXTURE0 + a->unit);
		gl.TexCoordPointer(a->size, a->type, a->stride, p);
		break;
	case 5: if (gl.FogCoordPointer) gl.FogCoordPointer(a->type, a->stride, p); break;
	case 6: if (gl.SecondaryColorPointer) gl.SecondaryColorPointer(a->size, a->type, a->stride, p); break;
	case 7:
		if (a->integer && gl.VertexAttribIPointer)
			gl.VertexAttribIPointer(a->unit, a->size, a->type, a->stride, p);
		else
			gl.VertexAttribPointer(a->unit, a->size, a->type, (uint8_t)a->normalized, a->stride, p);
		break;
	}
}

// Points GL at host copies of vertices [lo, hi) of every array that needs converting (instanced attributes: of the
// instances' elements). Returns false when nothing could be prepared (the draw then goes ahead unconverted).
static bool arrays_begin(struct gl_be_arrays* arrays, uint64_t lo, uint64_t hi, uint64_t instances)
{
	arrays->n = 0;
	arrays->bytes = false;
	if (!have_gl() || !gl.BindBuffer || !gl.VertexPointer || !gl.NormalPointer || !gl.ColorPointer ||
	    !gl.IndexPointer)
		return false;
	find_arrays(arrays);
	if (arrays->n == 0)
		return true;
	arrays->restore_buffer = get_int(GL_ARRAY_BUFFER_BINDING);
	gl.BindBuffer(GL_ARRAY_BUFFER, 0);
	for (size_t i = 0; i < arrays->n; i++) {
		struct gl_be_array* a = &arrays->a[i];
		const size_t esize = type_size(a->type);
		const size_t comps = packed_type(a->type) ? 1 : (a->size == GL_BGRA ? 4 : (size_t)(a->size > 0 ? a->size : 1));
		const size_t vsize = esize * comps;
		const size_t stride = a->stride > 0 ? (size_t)a->stride : vsize;
		uint64_t first = lo, last = hi;
		if (a->kind == 7 && a->divisor > 0) {
			first = 0;
			last = (instances + (uint64_t)a->divisor - 1) / (uint64_t)a->divisor;
		}
		if (last <= first || last - first > (1u << 24))
			continue;
		const size_t span = (size_t)(last - first - 1) * stride + vsize;
		if (a->buffer == 0)
			gl.BindBuffer(GL_ARRAY_BUFFER, 0);
		uint8_t* copy = malloc(span);
		if (copy == NULL)
			continue;
		if (a->buffer != 0) {
			// in a buffer object: read back, converted, and put into a buffer of its own that GL reads for this draw
			if (!gl.GenBuffers || !gl.BufferData || !gl.BufferSubData || !gl.GetBufferSubData) {
				free(copy);
				continue;
			}
			const intptr_t start = (intptr_t)(uintptr_t)a->guest + (intptr_t)(first * stride);
			gl.BindBuffer(GL_ARRAY_BUFFER, a->buffer);
			gl.GetBufferSubData(GL_ARRAY_BUFFER, start, (intptr_t)span, copy);
			for (uint64_t v = 0; v < last - first; v++)
				swap_elements(copy + v * stride, esize, comps);
			gl.GenBuffers(1, &a->temp);
			gl.BindBuffer(GL_ARRAY_BUFFER, a->temp);
			// vertex `first` is at offset first * stride, so that the vertex numbers stay the guest's
			gl.BufferData(GL_ARRAY_BUFFER, (intptr_t)(first * stride + span), NULL, GL_STREAM_DRAW);
			gl.BufferSubData(GL_ARRAY_BUFFER, (intptr_t)(first * stride), (intptr_t)span, copy);
			a->copy = copy;
			set_pointer(a, NULL);
			continue;
		}
		const uint8_t* src = a->guest + first * stride;
		if (emu_copy_from_guest(copy, src, span) != 0) {
			free(copy);
			continue;
		}
		for (uint64_t v = 0; v < last - first; v++)
			swap_elements(copy + v * stride, esize, comps);
		a->copy = copy;
		// the vertex numbers stay the guest's: GL reads vertex first at the copy's start
		set_pointer(a, copy - first * stride);
	}
	return true;
}

static void arrays_end(struct gl_be_arrays* arrays)
{
	if (arrays->n == 0)
		return;
	for (size_t i = 0; i < arrays->n; i++) {
		struct gl_be_array* a = &arrays->a[i];
		if (a->copy == NULL)
			continue;
		if (a->buffer != 0) {
			// the array points into its own buffer object again
			gl.BindBuffer(GL_ARRAY_BUFFER, a->buffer);
			set_pointer(a, a->guest);
			gl.DeleteBuffers(1, &a->temp);
		} else {
			gl.BindBuffer(GL_ARRAY_BUFFER, 0);
			set_pointer(a, a->guest);
		}
		free(a->copy);
		a->copy = NULL;
	}
	if (gl.ClientActiveTexture && gl.TexCoordPointer)
		gl.ClientActiveTexture((uint32_t)arrays->restore_unit);
	gl.BindBuffer(GL_ARRAY_BUFFER, (uint32_t)arrays->restore_buffer);
}

#pragma mark - Draws

// The words of the call as the frontend laid them out (thunks without a signature: integers and pointers only)
static int frame_words(const struct emu_i386_state* st, uint32_t* w, size_t n)
{
	const uint64_t at = (uint64_t)st->esp + 4u;
	return at + 4u * n > EMU_GUEST32_TOP || emu_copy_from_guest(w, (const void*)(uintptr_t)at, 4u * n) ? -EFAULT : 0;
}

static int call_sig(const char* name, const char** cache, struct emu_i386_state* st, void* fn, void** host_ptrs)
{
	if (*cache == NULL)
		*cache = emu_dlsym32_lookup_sig(name);
	return *cache ? emu_dlsym32_marshal_call_ptrs(fn, name, *cache, st, NULL, host_ptrs) : -EINVAL;
}

static int draw_arrays(struct emu_i386_state* st, void* fn, const char* name, const char** cache, bool instanced)
{
	uint32_t w[4];
	int rc = frame_words(st, w, instanced ? 4 : 3);
	if (rc != 0)
		return rc;
	const int32_t first = (int32_t)w[1], count = (int32_t)w[2];
	struct gl_be_arrays arrays;
	const bool prepared = first >= 0 && count > 0 &&
		arrays_begin(&arrays, (uint64_t)first, (uint64_t)first + (uint64_t)count, instanced ? w[3] : 1);
	rc = call_sig(name, cache, st, fn, NULL);
	if (prepared)
		arrays_end(&arrays);
	return rc;
}

static int thunk_glDrawArrays(struct emu_i386_state* st, void* fn)
{
	static const char* sig;
	return draw_arrays(st, fn, "glDrawArrays", &sig, false);
}

static int thunk_glDrawArraysInstanced(struct emu_i386_state* st, void* fn)
{
	static const char* sig;
	return draw_arrays(st, fn, "glDrawArraysInstanced", &sig, true);
}

// A host copy of `count` indices of `type` at guest address `addr`, and the range of vertices they name
static void* convert_indices(uint32_t addr, int32_t count, uint32_t type, int32_t base_vertex, uint64_t* lo,
	uint64_t* hi, uint32_t buffer)
{
	const size_t size = type == GL_UNSIGNED_INT ? 4 : (type == GL_UNSIGNED_SHORT ? 2 : 1);
	if ((addr == 0 && buffer == 0) || count <= 0 || (type != GL_UNSIGNED_INT && type != GL_UNSIGNED_SHORT && type != GL_UNSIGNED_BYTE))
		return NULL;
	uint8_t* copy = malloc((size_t)count * size);
	if (copy == NULL)
		return NULL;
	if (buffer != 0) {
		// the indices are in the element array buffer, at offset `addr`: read back
		if (!gl.GetBufferSubData) {
			free(copy);
			return NULL;
		}
		gl.GetBufferSubData(GL_ELEMENT_ARRAY_BUFFER, (intptr_t)addr, (intptr_t)((size_t)count * size), copy);
	} else if (emu_copy_from_guest(copy, (const void*)(uintptr_t)addr, (size_t)count * size) != 0) {
		free(copy);
		return NULL;
	}
	swap_elements(copy, size, (size_t)count);
	for (int32_t i = 0; i < count; i++) {
		uint32_t v;
		if (size == 4) memcpy(&v, copy + 4 * (size_t)i, 4);
		else if (size == 2) { uint16_t h; memcpy(&h, copy + 2 * (size_t)i, 2); v = h; }
		else v = copy[i];
		const int64_t vertex = (int64_t)v + base_vertex;
		if (vertex < 0)
			continue;
		if ((uint64_t)vertex < *lo)
			*lo = (uint64_t)vertex;
		if ((uint64_t)vertex + 1 > *hi)
			*hi = (uint64_t)vertex + 1;
	}
	return copy;
}

// glDrawElements and its variants: the arguments are (mode, [start, end,] count, type, indices, [instances,]
// [base vertex])
static int draw_elements(struct emu_i386_state* st, void* fn, const char* name, const char** cache, int range,
	int instances_arg, int base_vertex_arg)
{
	uint32_t w[8];
	const size_t nargs = (size_t)(4 + range * 2 + (instances_arg >= 0) + (base_vertex_arg >= 0));
	int rc = frame_words(st, w, nargs);
	if (rc != 0)
		return rc;
	const size_t at = (size_t)range * 2;
	const int32_t count = (int32_t)w[1 + at];
	const uint32_t type = w[2 + at], indices = w[3 + at];
	const uint64_t instances = instances_arg >= 0 ? w[instances_arg] : 1;
	const int32_t base_vertex = base_vertex_arg >= 0 ? (int32_t)w[base_vertex_arg] : 0;
	void* host_ptrs[GL_BE_MAX_ARGS] = { NULL };
	void* copy = NULL;
	uint64_t lo = UINT64_MAX, hi = 0;
	struct gl_be_arrays arrays;
	bool prepared = false;
	// indices in an element array buffer are an offset into it: they are read back and converted into a buffer of their
	// own (the offset stays the same), which replaces the element array buffer for the draw
	const uint32_t element_buffer = have_gl() ? (uint32_t)get_int(GL_ELEMENT_ARRAY_BUFFER_BINDING) : 0;
	uint32_t temp = 0;
	if (have_gl()) {
		copy = convert_indices(indices, count, type, base_vertex, &lo, &hi, element_buffer);
		if (element_buffer == 0) {
			host_ptrs[3 + at] = copy;
		} else if (copy != NULL && gl.GenBuffers && gl.BufferData && gl.BufferSubData && gl.BindBuffer) {
			const size_t size = type == GL_UNSIGNED_INT ? 4 : (type == GL_UNSIGNED_SHORT ? 2 : 1);
			gl.GenBuffers(1, &temp);
			gl.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, temp);
			gl.BufferData(GL_ELEMENT_ARRAY_BUFFER, (intptr_t)(indices + (size_t)count * size), NULL, GL_STREAM_DRAW);
			gl.BufferSubData(GL_ELEMENT_ARRAY_BUFFER, (intptr_t)indices, (intptr_t)((size_t)count * size), copy);
		}
		if (copy != NULL && hi > lo)
			prepared = arrays_begin(&arrays, lo, hi, instances);
	}
	rc = call_sig(name, cache, st, fn, host_ptrs);
	if (prepared)
		arrays_end(&arrays);
	if (temp != 0) {
		gl.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, element_buffer);
		gl.DeleteBuffers(1, &temp);
	}
	free(copy);
	return rc;
}

#define DRAW_ELEMENTS(fname, range, inst, base) \
	static int thunk_##fname(struct emu_i386_state* st, void* fn) \
	{ \
		static const char* sig; \
		return draw_elements(st, fn, #fname, &sig, range, inst, base); \
	}
DRAW_ELEMENTS(glDrawElements, 0, -1, -1)
DRAW_ELEMENTS(glDrawElementsBaseVertex, 0, -1, 4)
DRAW_ELEMENTS(glDrawElementsInstanced, 0, 4, -1)
DRAW_ELEMENTS(glDrawElementsInstancedBaseVertex, 0, 4, 5)
DRAW_ELEMENTS(glDrawRangeElements, 1, -1, -1)
DRAW_ELEMENTS(glDrawRangeElementsBaseVertex, 1, -1, 6)
#undef DRAW_ELEMENTS

// glMultiDrawArrays(mode, first[], count[], drawcount)
static int thunk_glMultiDrawArrays(struct emu_i386_state* st, void* fn)
{
	static const char* sig;
	uint32_t w[4];
	int rc = frame_words(st, w, 4);
	if (rc != 0)
		return rc;
	const int32_t n = (int32_t)w[3];
	void* host_ptrs[GL_BE_MAX_ARGS] = { NULL };
	int32_t* first = n > 0 ? calloc((size_t)n, 4) : NULL;
	int32_t* count = n > 0 ? calloc((size_t)n, 4) : NULL;
	uint64_t lo = UINT64_MAX, hi = 0;
	if (first && count && w[1] && w[2]) {
		for (int32_t i = 0; i < n; i++) {
			first[i] = (int32_t)emu_hostlib32_load32((const void*)(uintptr_t)(w[1] + 4u * (uint32_t)i));
			count[i] = (int32_t)emu_hostlib32_load32((const void*)(uintptr_t)(w[2] + 4u * (uint32_t)i));
			if (first[i] >= 0 && count[i] > 0) {
				if ((uint64_t)first[i] < lo) lo = (uint64_t)first[i];
				if ((uint64_t)first[i] + (uint64_t)count[i] > hi) hi = (uint64_t)first[i] + (uint64_t)count[i];
			}
		}
		host_ptrs[1] = first;
		host_ptrs[2] = count;
	}
	struct gl_be_arrays arrays;
	const bool prepared = hi > lo && arrays_begin(&arrays, lo, hi, 1);
	rc = call_sig("glMultiDrawArrays", &sig, st, fn, host_ptrs);
	if (prepared)
		arrays_end(&arrays);
	free(first);
	free(count);
	return rc;
}

// glMultiDrawElements(mode, count[], type, indices[], drawcount[, basevertex[]]): no signature (an array of pointers)
static int multi_draw_elements(struct emu_i386_state* st, void* fn, bool base_vertex)
{
	uint32_t w[6];
	int rc = frame_words(st, w, base_vertex ? 6 : 5);
	if (rc != 0)
		return rc;
	const int32_t n = (int32_t)w[4];
	if (n <= 0 || w[1] == 0 || w[3] == 0) {
		((void (*)(uint32_t, const void*, uint32_t, const void*, int32_t, const void*))fn)(w[0], NULL, w[2], NULL, n,
			NULL);
		return 0;
	}
	int32_t* count = calloc((size_t)n, 4);
	int32_t* bases = base_vertex ? calloc((size_t)n, 4) : NULL;
	void** lists = calloc((size_t)n, sizeof(void*));
	uint64_t lo = UINT64_MAX, hi = 0;
	const bool elements_buffer = have_gl() && get_int(GL_ELEMENT_ARRAY_BUFFER_BINDING) != 0;
	if (count && lists && (!base_vertex || bases)) {
		for (int32_t i = 0; i < n; i++) {
			count[i] = (int32_t)emu_hostlib32_load32((const void*)(uintptr_t)(w[1] + 4u * (uint32_t)i));
			if (bases)
				bases[i] = w[5] ? (int32_t)emu_hostlib32_load32((const void*)(uintptr_t)(w[5] + 4u * (uint32_t)i)) : 0;
			const uint32_t addr = emu_hostlib32_load32((const void*)(uintptr_t)(w[3] + 4u * (uint32_t)i));
			lists[i] = elements_buffer ? (void*)(uintptr_t)addr :
				convert_indices(addr, count[i], w[2], bases ? bases[i] : 0, &lo, &hi, 0);
		}
		struct gl_be_arrays arrays;
		const bool prepared = !elements_buffer && hi > lo && arrays_begin(&arrays, lo, hi, 1);
		if (base_vertex)
			((void (*)(uint32_t, const int32_t*, uint32_t, void* const*, int32_t, const int32_t*))fn)(w[0], count,
				w[2], lists, n, bases);
		else
			((void (*)(uint32_t, const int32_t*, uint32_t, void* const*, int32_t))fn)(w[0], count, w[2], lists, n);
		if (prepared)
			arrays_end(&arrays);
		for (int32_t i = 0; i < n && !elements_buffer; i++)
			free(lists[i]);
	} else {
		rc = -ENOMEM;
	}
	free(count);
	free(bases);
	free(lists);
	st->eax = 0;
	return rc;
}

static int thunk_glMultiDrawElements(struct emu_i386_state* st, void* fn)
{
	return multi_draw_elements(st, fn, false);
}

static int thunk_glMultiDrawElementsBaseVertex(struct emu_i386_state* st, void* fn)
{
	return multi_draw_elements(st, fn, true);
}

#pragma mark - Other functions with data of their own kind

// glCallLists(n, type, lists): the list names have the size of their type (GL_2_BYTES to GL_4_BYTES are sequences of
// bytes, most significant first, the same in either byte order)
static int thunk_glCallLists(struct emu_i386_state* st, void* fn)
{
	static const char* sig;
	uint32_t w[3];
	int rc = frame_words(st, w, 3);
	if (rc != 0)
		return rc;
	const int32_t n = (int32_t)w[0];
	const uint32_t type = w[1];
	const size_t size = (type == GL_SHORT || type == GL_UNSIGNED_SHORT) ? 2 :
		((type == GL_INT || type == GL_UNSIGNED_INT || type == GL_FLOAT) ? 4 : 0);
	void* host_ptrs[GL_BE_MAX_ARGS] = { NULL };
	void* copy = NULL;
	if (size && n > 0 && w[2] != 0 && (copy = malloc((size_t)n * size)) != NULL) {
		if (emu_copy_from_guest(copy, (const void*)(uintptr_t)w[2], (size_t)n * size) == 0) {
			swap_elements(copy, size, (size_t)n);
			host_ptrs[2] = copy;
		}
	}
	rc = call_sig("glCallLists", &sig, st, fn, host_ptrs);
	free(copy);
	return rc;
}

#define GL_FEEDBACK_BUFFER_SIZE 0x0DF1
#define GL_SELECTION_BUFFER_SIZE 0x0DF4

// glRenderMode: the values GL wrote into the feedback or selection buffer while the mode was on, in the guest's order
static int thunk_glRenderMode(struct emu_i386_state* st, void* fn)
{
	static const char* sig;
	const int32_t previous = have_gl() ? get_int(GL_RENDER_MODE) : 0;
	int rc = call_sig("glRenderMode", &sig, st, fn, NULL);
	if (rc != 0 || (previous != GL_FEEDBACK && previous != GL_SELECT))
		return rc;
	const int32_t result = (int32_t)st->eax;
	void* buffer = NULL;
	gl.GetPointerv(previous == GL_FEEDBACK ? GL_FEEDBACK_BUFFER_POINTER : GL_SELECTION_BUFFER_POINTER, &buffer);
	const int32_t size = get_int(previous == GL_FEEDBACK ? GL_FEEDBACK_BUFFER_SIZE : GL_SELECTION_BUFFER_SIZE);
	if (buffer == NULL || size <= 0 || result == 0)
		return rc;
	uint32_t* values = buffer;
	size_t n;
	if (previous == GL_FEEDBACK) {
		// the number of values, or (negative) an overflow, which filled the buffer
		n = result > 0 && result < size ? (size_t)result : (size_t)size;
	} else {
		// hit records: the number of names, the depth range, the names
		const int32_t hits = result > 0 ? result : INT32_MAX;
		n = 0;
		for (int32_t h = 0; h < hits && n < (size_t)size; h++) {
			const uint32_t names = values[n];
			n += 3 + (size_t)names;
		}
		if (n > (size_t)size)
			n = (size_t)size;
	}
	swap_elements(values, 4, n);
	return rc;
}

// Pointer queries: the pointer the guest gave (client arrays are left pointing at the guest's memory), stored in the
// guest's order. glGetPointerv(pname, params) and glGetVertexAttribPointerv(index, pname, pointer); glGetBufferPointerv
// is emu_dlsym32_gl_map.c's.
static int store_pointer(uint32_t guest_slot, void* value)
{
	if ((uintptr_t)value >= EMU_GUEST32_TOP) {
		dprintf(2, "[mldr/emu32] ppc GL pointer %p is above 4 GiB\n", value);
		value = NULL;
	}
	if (guest_slot == 0)
		return 0;
	emu_hostlib32_store32((void*)(uintptr_t)guest_slot, (uint32_t)(uintptr_t)value);
	return 0;
}

static int thunk_glGetPointerv(struct emu_i386_state* st, void* fn)
{
	uint32_t w[2];
	int rc = frame_words(st, w, 2);
	if (rc != 0)
		return rc;
	void* value = NULL;
	((void (*)(uint32_t, void**))fn)(w[0], &value);
	st->eax = 0;
	return store_pointer(w[1], value);
}

static int thunk_get_pointer3(struct emu_i386_state* st, void* fn)
{
	uint32_t w[3];
	int rc = frame_words(st, w, 3);
	if (rc != 0)
		return rc;
	void* value = NULL;
	((void (*)(uint32_t, uint32_t, void**))fn)(w[0], w[1], &value);
	st->eax = 0;
	return store_pointer(w[2], value);
}

// An array of n guest pointers (each to bytes: strings), as host pointers; NULL when addr is 0 or n not positive
static void** widen_pointers(uint32_t addr, int32_t n)
{
	if (addr == 0 || n <= 0)
		return NULL;
	void** out = calloc((size_t)n, sizeof(void*));
	for (int32_t i = 0; out && i < n; i++)
		out[i] = (void*)(uintptr_t)emu_hostlib32_load32((const void*)(uintptr_t)(addr + 4u * (uint32_t)i));
	return out;
}

static int32_t* convert_ints(uint32_t addr, int32_t n)
{
	if (addr == 0 || n <= 0)
		return NULL;
	int32_t* out = calloc((size_t)n, 4);
	for (int32_t i = 0; out && i < n; i++)
		out[i] = (int32_t)emu_hostlib32_load32((const void*)(uintptr_t)(addr + 4u * (uint32_t)i));
	return out;
}

// glShaderSource(shader, count, strings, lengths) and glShaderSourceARB
static int thunk_glShaderSource(struct emu_i386_state* st, void* fn)
{
	uint32_t w[4];
	int rc = frame_words(st, w, 4);
	if (rc != 0)
		return rc;
	const int32_t n = (int32_t)w[1];
	void** strings = widen_pointers(w[2], n);
	int32_t* lengths = convert_ints(w[3], n);
	((void (*)(uint32_t, int32_t, void* const*, const int32_t*))fn)(w[0], n, strings, lengths);
	free(strings);
	free(lengths);
	st->eax = 0;
	return 0;
}

// glTransformFeedbackVaryings(program, count, varyings, mode)
static int thunk_glTransformFeedbackVaryings(struct emu_i386_state* st, void* fn)
{
	uint32_t w[4];
	int rc = frame_words(st, w, 4);
	if (rc != 0)
		return rc;
	void** names = widen_pointers(w[2], (int32_t)w[1]);
	((void (*)(uint32_t, int32_t, void* const*, uint32_t))fn)(w[0], (int32_t)w[1], names, w[3]);
	free(names);
	st->eax = 0;
	return 0;
}

// glGetUniformIndices(program, count, names, indices)
static int thunk_glGetUniformIndices(struct emu_i386_state* st, void* fn)
{
	uint32_t w[4];
	int rc = frame_words(st, w, 4);
	if (rc != 0)
		return rc;
	const int32_t n = (int32_t)w[1];
	void** names = widen_pointers(w[2], n);
	uint32_t* indices = n > 0 ? calloc((size_t)n, 4) : NULL;
	((void (*)(uint32_t, int32_t, void* const*, uint32_t*))fn)(w[0], n, names, indices);
	for (int32_t i = 0; indices && w[3] && i < n; i++)
		emu_hostlib32_store32((void*)(uintptr_t)(w[3] + 4u * (uint32_t)i), indices[i]);
	free(names);
	free(indices);
	st->eax = 0;
	return 0;
}

#pragma mark - glArrayElement

// glArrayElement reads the client arrays while GL is between glBegin and glEnd, where the arrays can be neither
// queried nor pointed elsewhere. The bridge therefore notes what is enabled (at glBegin, again only after the state
// may have changed), and gives the element's values, converted, to the immediate mode calls itself. Arrays in buffer objects and packed or fixed-point types are left to
// the host's glArrayElement, unconverted.

static struct {
	void (*ArrayElement)(int32_t);
	void (*Vertex[3])(const double*);        // 2, 3 and 4 components
	void (*Color[2])(const double*);         // 3 and 4
	void (*MultiTexCoord[4])(uint32_t, const double*);
	void (*Normal)(const double*);
	void (*SecondaryColor)(const double*);
	void (*Index)(const double*);
	void (*FogCoord)(double);
	void (*EdgeFlag)(uint8_t);
	void (*VertexAttrib)(uint32_t, const double*);
	void (*VertexAttribI)(uint32_t, const int32_t*);
	void (*VertexAttribIu)(uint32_t, const uint32_t*);
} glim;

static void resolve_immediate(void)
{
#define I(f, name) glim.f = (__typeof__(glim.f))host_gl_symbol("gl" name)
	I(ArrayElement, "ArrayElement");
	I(Vertex[0], "Vertex2dv"); I(Vertex[1], "Vertex3dv"); I(Vertex[2], "Vertex4dv");
	I(Color[0], "Color3dv"); I(Color[1], "Color4dv");
	I(MultiTexCoord[0], "MultiTexCoord1dv"); I(MultiTexCoord[1], "MultiTexCoord2dv");
	I(MultiTexCoord[2], "MultiTexCoord3dv"); I(MultiTexCoord[3], "MultiTexCoord4dv");
	I(Normal, "Normal3dv"); I(SecondaryColor, "SecondaryColor3dv"); I(Index, "Indexdv");
	I(FogCoord, "FogCoordd"); I(EdgeFlag, "EdgeFlag");
	I(VertexAttrib, "VertexAttrib4dv"); I(VertexAttribI, "VertexAttribI4iv"); I(VertexAttribIu, "VertexAttribI4uiv");
#undef I
}

// What one context's glArrayElement reads, kept until a call that changes client array state, or a switch of contexts
struct element_arrays {
	void* context;
	struct element_arrays* next;
	bool stale;
	bool host;   // something here cannot be converted: the host's glArrayElement is used
	const uint8_t* edge_flags; // guest memory, or NULL
	int32_t edge_stride;
	struct gl_be_arrays arrays;
};

static __thread struct {
	struct element_arrays* state; // the record of the context this thread used last
	bool in_begin;
} g_elements;

static struct element_arrays* g_element_arrays;
static pthread_mutex_t g_element_lock = PTHREAD_MUTEX_INITIALIZER;

static void* (*egl_current_context)(void);
static void* (*glx_current_context)(void);

static void resolve_current_context(void)
{
	void* egl = dlopen("libEGL.so.1", RTLD_LAZY | RTLD_NOLOAD);
	if (egl)
		egl_current_context = (void* (*)(void))dlsym(egl, "eglGetCurrentContext");
	glx_current_context = (void* (*)(void))host_gl_symbol("glXGetCurrentContext");
}

static void* current_context(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, resolve_current_context);
	void* context = egl_current_context ? egl_current_context() : NULL;
	if (context == NULL && glx_current_context)
		context = glx_current_context();
	return context;
}

// The record of the current context; NULL without one, or without memory
static struct element_arrays* current_arrays(void)
{
	void* context = current_context();
	if (context == NULL)
		return NULL;
	if (g_elements.state != NULL && g_elements.state->context == context)
		return g_elements.state;
	pthread_mutex_lock(&g_element_lock);
	struct element_arrays* state = g_element_arrays;
	while (state != NULL && state->context != context)
		state = state->next;
	if (state == NULL && (state = calloc(1, sizeof(*state))) != NULL) {
		state->context = context;
		state->next = g_element_arrays;
		g_element_arrays = state;
	}
	pthread_mutex_unlock(&g_element_lock);
	// the thread has switched to this context: it may have been used elsewhere since
	if (state != NULL)
		state->stale = true;
	g_elements.state = state;
	return state;
}

// The current context's client array state may change
static void arrays_changed(void)
{
	if (!g_has_client_arrays)
		return;
	struct element_arrays* state = current_arrays();
	if (state != NULL)
		state->stale = true;
}

// The record of the current context, brought up to date. Must not be called between glBegin and glEnd.
static struct element_arrays* note_arrays(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	if (!have_gl())
		return NULL;
	pthread_once(&once, resolve_immediate);
	struct element_arrays* state = current_arrays();
	if (state == NULL || !state->stale)
		return state;
	state->arrays.bytes = true;
	find_arrays(&state->arrays);
	state->host = false;
	for (size_t i = 0; i < state->arrays.n; i++) {
		const struct gl_be_array* a = &state->arrays.a[i];
		if (a->buffer != 0 || packed_type(a->type) || a->type == GL_FIXED)
			state->host = true;
	}
	state->edge_flags = NULL;
	if (gl.IsEnabled(GL_EDGE_FLAG_ARRAY)) {
		void* p = NULL;
		if (get_int(GL_EDGE_FLAG_ARRAY_BUFFER_BINDING) != 0)
			state->host = true;
		gl.GetPointerv(GL_EDGE_FLAG_ARRAY_POINTER, &p);
		state->edge_flags = p;
		state->edge_stride = get_int(GL_EDGE_FLAG_ARRAY_STRIDE);
	}
	state->stale = false;
	return state;
}

// Component i of the element at p (in the host's byte order), as GL converts it for an attribute: integers that are
// normalized map to [0, 1] or [-1, 1] (OpenGL 2.1, table 2.9)
static double component(const uint8_t* p, uint32_t type, size_t i, bool normalized)
{
	switch (type) {
	case GL_BYTE: { int8_t v = (int8_t)p[i]; return normalized ? (2.0 * v + 1.0) / 255.0 : v; }
	case GL_UNSIGNED_BYTE: return normalized ? p[i] / 255.0 : p[i];
	case GL_SHORT: { int16_t v; memcpy(&v, p + 2 * i, 2); return normalized ? (2.0 * v + 1.0) / 65535.0 : v; }
	case GL_UNSIGNED_SHORT: { uint16_t v; memcpy(&v, p + 2 * i, 2); return normalized ? v / 65535.0 : v; }
	case GL_INT: { int32_t v; memcpy(&v, p + 4 * i, 4); return normalized ? (2.0 * v + 1.0) / 4294967295.0 : v; }
	case GL_UNSIGNED_INT: { uint32_t v; memcpy(&v, p + 4 * i, 4); return normalized ? v / 4294967295.0 : v; }
	case GL_FLOAT: { float v; memcpy(&v, p + 4 * i, 4); return v; }
	case GL_DOUBLE: { double v; memcpy(&v, p + 8 * i, 8); return v; }
	case GL_HALF_FLOAT: {
		uint16_t h; memcpy(&h, p + 2 * i, 2);
		const int exponent = (h >> 10) & 0x1f;
		const double mantissa = h & 0x3ff, sign = (h & 0x8000) ? -1.0 : 1.0;
		if (exponent == 0)
			return sign * __builtin_ldexp(mantissa, -24);
		if (exponent == 31)
			return mantissa != 0 ? __builtin_nan("") : sign * __builtin_inf();
		return sign * __builtin_ldexp(1024.0 + mantissa, exponent - 25);
	}
	}
	return 0;
}

// The element `index` of an array, given to GL as the current value (or, for the vertex, as a vertex)
static void give_element(const struct gl_be_array* a, int32_t index)
{
	const size_t esize = type_size(a->type) ? type_size(a->type) : 1;
	const bool bgra = a->size == GL_BGRA;
	const size_t comps = bgra ? 4 : (a->size > 0 && a->size <= 4 ? (size_t)a->size : 1);
	const size_t stride = a->stride > 0 ? (size_t)a->stride : esize * comps;
	uint8_t raw[32];
	if (emu_copy_from_guest(raw, a->guest + (ptrdiff_t)index * (ptrdiff_t)stride, esize * comps) != 0)
		return;
	swap_elements(raw, esize, comps);
	if (a->kind == 7 && a->integer) {
		int32_t v[4] = { 0, 0, 0, 1 };
		for (size_t i = 0; i < comps; i++)
			v[i] = (int32_t)(int64_t)component(raw, a->type, i, false);
		if (a->type == GL_UNSIGNED_BYTE || a->type == GL_UNSIGNED_SHORT || a->type == GL_UNSIGNED_INT) {
			if (glim.VertexAttribIu)
				glim.VertexAttribIu(a->unit, (const uint32_t*)v);
		} else if (glim.VertexAttribI) {
			glim.VertexAttribI(a->unit, v);
		}
		return;
	}
	// colors and normals are normalized, vertices, texture coordinates, fog and color indices are not
	const bool normalized = a->kind == 1 || a->kind == 2 || a->kind == 6 || (a->kind == 7 && a->normalized);
	double v[4] = { 0, 0, 0, 1 };
	for (size_t i = 0; i < comps; i++)
		v[i] = component(raw, a->type, i, normalized);
	if (bgra) {
		const double blue = v[0];
		v[0] = v[2];
		v[2] = blue;
	}
	switch (a->kind) {
	case 0: if (comps >= 2 && glim.Vertex[comps - 2]) glim.Vertex[comps - 2](v); break;
	case 1: if (glim.Normal) glim.Normal(v); break;
	case 2: if (comps >= 3 && glim.Color[comps - 3]) glim.Color[comps - 3](v); break;
	case 3: if (glim.Index) glim.Index(v); break;
	case 4: if (glim.MultiTexCoord[comps - 1]) glim.MultiTexCoord[comps - 1](GL_TEXTURE0 + a->unit, v); break;
	case 5: if (glim.FogCoord) glim.FogCoord(v[0]); break;
	case 6: if (glim.SecondaryColor) glim.SecondaryColor(v); break;
	case 7: if (glim.VertexAttrib) glim.VertexAttrib(a->unit, v); break;
	}
}

static int thunk_glArrayElement(struct emu_i386_state* st, void* fn)
{
	uint32_t w[1];
	const int rc = frame_words(st, w, 1);
	if (rc != 0)
		return rc;
	const int32_t index = (int32_t)w[0];
	// inside glBegin the arrays cannot change, and could not be queried
	const struct element_arrays* state = g_elements.in_begin ? g_elements.state : note_arrays();
	st->eax = 0;
	if (state == NULL || state->stale || state->host || index < 0) {
		void (*host)(int32_t) = (void (*)(int32_t))fn;
		host(index);
		return 0;
	}
	if (state->edge_flags != NULL && glim.EdgeFlag) {
		const size_t stride = state->edge_stride > 0 ? (size_t)state->edge_stride : 1;
		uint8_t flag;
		if (emu_copy_from_guest(&flag, state->edge_flags + (ptrdiff_t)index * (ptrdiff_t)stride, 1) == 0)
			glim.EdgeFlag(flag);
	}
	// the vertex last: generic attribute 0 if it is enabled, else the vertex array
	const struct gl_be_array* vertex = NULL;
	for (size_t i = 0; i < state->arrays.n; i++) {
		const struct gl_be_array* a = &state->arrays.a[i];
		if (a->kind == 7 && a->unit == 0)
			vertex = a;
		else if (a->kind == 0) {
			if (vertex == NULL)
				vertex = a;
		} else
			give_element(a, index);
	}
	if (vertex != NULL)
		give_element(vertex, index);
	return 0;
}

static int thunk_glBegin(struct emu_i386_state* st, void* fn)
{
	static const char* sig;
	// only a program that has set a client array can call glArrayElement
	if (g_has_client_arrays && !g_elements.in_begin)
		note_arrays();
	g_elements.in_begin = true;
	return call_sig("glBegin", &sig, st, fn, NULL);
}

static int thunk_glEnd(struct emu_i386_state* st, void* fn)
{
	static const char* sig;
	g_elements.in_begin = false;
	return call_sig("glEnd", &sig, st, fn, NULL);
}

// Functions whose pointer GL keeps or reads later (the client arrays, the feedback and selection buffers): passed as
// they are; the draws and glRenderMode convert what GL reads or wrote
static int keep_pointer(const char* name, const char** cache, struct emu_i386_state* st, void* fn)
{
	g_has_client_arrays = true;
	const int rc = call_sig(name, cache, st, fn, NULL);
	arrays_changed();
	return rc;
}

#define KEEP(fname) \
	static int thunk_##fname(struct emu_i386_state* st, void* fn) \
	{ \
		static const char* sig; \
		return keep_pointer(#fname, &sig, st, fn); \
	}
KEEP(glColorPointer)
KEEP(glEdgeFlagPointer)
KEEP(glFeedbackBuffer)
KEEP(glFogCoordPointer)
KEEP(glIndexPointer)
KEEP(glInterleavedArrays)
KEEP(glNormalPointer)
KEEP(glSecondaryColorPointer)
KEEP(glSelectBuffer)
KEEP(glTexCoordPointer)
KEEP(glVertexAttribIPointer)
KEEP(glVertexAttribPointer)
KEEP(glVertexPointer)
#undef KEEP

// The other calls that change client array state
#define CHANGES(fname) \
	static int thunk_##fname(struct emu_i386_state* st, void* fn) \
	{ \
		static const char* sig; \
		const int rc = call_sig(#fname, &sig, st, fn, NULL); \
		arrays_changed(); \
		return rc; \
	}
CHANGES(glBindBuffer)
CHANGES(glBindBufferARB)
CHANGES(glBindVertexArray)
CHANGES(glClientActiveTexture)
CHANGES(glClientActiveTextureARB)
CHANGES(glDisableClientState)
CHANGES(glDisableVertexAttribArray)
CHANGES(glDisableVertexAttribArrayARB)
CHANGES(glEnableClientState)
CHANGES(glEnableVertexAttribArray)
CHANGES(glEnableVertexAttribArrayARB)
CHANGES(glPopClientAttrib)
CHANGES(glVertexAttribDivisor)
CHANGES(glVertexAttribDivisorARB)
#undef CHANGES

#pragma mark - Lookup

static struct emu_dlsym32_thunk g_thunks[] = {
	{ "glVertexAttribDivisorARB", thunk_glVertexAttribDivisorARB, true },
	{ "glVertexAttribDivisor", thunk_glVertexAttribDivisor, true },
	{ "glPopClientAttrib", thunk_glPopClientAttrib, true },
	{ "glEnableVertexAttribArrayARB", thunk_glEnableVertexAttribArrayARB, true },
	{ "glEnableVertexAttribArray", thunk_glEnableVertexAttribArray, true },
	{ "glEnableClientState", thunk_glEnableClientState, true },
	{ "glDisableVertexAttribArrayARB", thunk_glDisableVertexAttribArrayARB, true },
	{ "glDisableVertexAttribArray", thunk_glDisableVertexAttribArray, true },
	{ "glDisableClientState", thunk_glDisableClientState, true },
	{ "glClientActiveTextureARB", thunk_glClientActiveTextureARB, true },
	{ "glClientActiveTexture", thunk_glClientActiveTexture, true },
	{ "glBindVertexArray", thunk_glBindVertexArray, true },
	{ "glBindBufferARB", thunk_glBindBufferARB, true },
	{ "glBindBuffer", thunk_glBindBuffer, true },
	{ "glArrayElement", thunk_glArrayElement, true },
	{ "glArrayElementEXT", thunk_glArrayElement, true },
	{ "glBegin", thunk_glBegin, true },
	{ "glEnd", thunk_glEnd, true },
	{ "glCallLists", thunk_glCallLists, true },
	{ "glColorPointer", thunk_glColorPointer, true },
	{ "glDrawArrays", thunk_glDrawArrays, true },
	{ "glDrawArraysInstanced", thunk_glDrawArraysInstanced, true },
	{ "glDrawArraysInstancedARB", thunk_glDrawArraysInstanced, true },
	{ "glDrawArraysInstancedEXT", thunk_glDrawArraysInstanced, true },
	{ "glDrawElements", thunk_glDrawElements, true },
	{ "glDrawElementsBaseVertex", thunk_glDrawElementsBaseVertex, true },
	{ "glDrawElementsInstanced", thunk_glDrawElementsInstanced, true },
	{ "glDrawElementsInstancedARB", thunk_glDrawElementsInstanced, true },
	{ "glDrawElementsInstancedBaseVertex", thunk_glDrawElementsInstancedBaseVertex, true },
	{ "glDrawElementsInstancedEXT", thunk_glDrawElementsInstanced, true },
	{ "glDrawRangeElements", thunk_glDrawRangeElements, true },
	{ "glDrawRangeElementsBaseVertex", thunk_glDrawRangeElementsBaseVertex, true },
	{ "glDrawRangeElementsEXT", thunk_glDrawRangeElements, true },
	{ "glEdgeFlagPointer", thunk_glEdgeFlagPointer, true },
	{ "glFeedbackBuffer", thunk_glFeedbackBuffer, true },
	{ "glFogCoordPointer", thunk_glFogCoordPointer, true },
	{ "glFogCoordPointerEXT", thunk_glFogCoordPointer, true },
	{ "glGetPointerv", thunk_glGetPointerv, true },
	{ "glGetPointervEXT", thunk_glGetPointerv, true },
	{ "glGetUniformIndices", thunk_glGetUniformIndices, true },
	{ "glGetVertexAttribPointerv", thunk_get_pointer3, true },
	{ "glGetVertexAttribPointervARB", thunk_get_pointer3, true },
	{ "glGetVertexAttribPointervNV", thunk_get_pointer3, true },
	{ "glIndexPointer", thunk_glIndexPointer, true },
	{ "glInterleavedArrays", thunk_glInterleavedArrays, true },
	{ "glMultiDrawArrays", thunk_glMultiDrawArrays, true },
	{ "glMultiDrawArraysEXT", thunk_glMultiDrawArrays, true },
	{ "glMultiDrawElements", thunk_glMultiDrawElements, true },
	{ "glMultiDrawElementsBaseVertex", thunk_glMultiDrawElementsBaseVertex, true },
	{ "glMultiDrawElementsEXT", thunk_glMultiDrawElements, true },
	{ "glNormalPointer", thunk_glNormalPointer, true },
	{ "glRenderMode", thunk_glRenderMode, true },
	{ "glSecondaryColorPointer", thunk_glSecondaryColorPointer, true },
	{ "glSecondaryColorPointerEXT", thunk_glSecondaryColorPointer, true },
	{ "glSelectBuffer", thunk_glSelectBuffer, true },
	{ "glShaderSource", thunk_glShaderSource, true },
	{ "glShaderSourceARB", thunk_glShaderSource, true },
	{ "glTexCoordPointer", thunk_glTexCoordPointer, true },
	{ "glTransformFeedbackVaryings", thunk_glTransformFeedbackVaryings, true },
	{ "glTransformFeedbackVaryingsEXT", thunk_glTransformFeedbackVaryings, true },
	{ "glVertexAttribIPointer", thunk_glVertexAttribIPointer, true },
	{ "glVertexAttribIPointerEXT", thunk_glVertexAttribIPointer, true },
	{ "glVertexAttribPointer", thunk_glVertexAttribPointer, true },
	{ "glVertexAttribPointerARB", thunk_glVertexAttribPointer, true },
	{ "glVertexPointer", thunk_glVertexPointer, true },
};

#define GL_BE_FN(fname, ...) { #fname, thunk_##fname, true },
static struct emu_dlsym32_thunk g_generated[] = {
#include "emu_dlsym32_gl_be.inc"
};
#undef GL_BE_FN

static int cmp_thunk(const void* a, const void* b)
{
	return strcmp(((const struct emu_dlsym32_thunk*)a)->name, ((const struct emu_dlsym32_thunk*)b)->name);
}

static pthread_once_t g_sorted = PTHREAD_ONCE_INIT;

static void sort_tables(void)
{
	qsort(g_thunks, sizeof(g_thunks) / sizeof(g_thunks[0]), sizeof(g_thunks[0]), cmp_thunk);
	qsort(g_generated, sizeof(g_generated) / sizeof(g_generated[0]), sizeof(g_generated[0]), cmp_thunk);
}

const struct emu_dlsym32_thunk* emu_dlsym32_gl_be_thunk_find(const char* name)
{
	if (name == NULL || emu_hostlib32_guest_abi() != EMU_HL_ABI_PPC32)
		return NULL;
	pthread_once(&g_sorted, sort_tables);
	const struct emu_dlsym32_thunk key = { .name = name };
	const struct emu_dlsym32_thunk* row = bsearch(&key, g_thunks, sizeof(g_thunks) / sizeof(g_thunks[0]),
		sizeof(g_thunks[0]), cmp_thunk);
	if (row == NULL)
		row = bsearch(&key, g_generated, sizeof(g_generated) / sizeof(g_generated[0]), sizeof(g_generated[0]),
			cmp_thunk);
	return row;
}
