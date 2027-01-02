/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_arm64_hostcall.h"
#include "emu_arm64_backend.h"
#include "emu_arm64_vm.h"
#include "../emu_hostlib.h"

#include <dlfcn.h>
#include <errno.h>
#include <link.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

// The largest aggregate passed by value, the most arguments of one call (variadic ones included) and the most
// eightbytes of stack arguments on either side.
#define MAX_VALUE 512
#define MAX_ARGS 96
#define MAX_STACK 256
// A synchronous callback runs below the red zone of the guest code that called the host.
#define RED_ZONE 128
// Host libraries live above the guest's 4 GiB __PAGEZERO.
#define HOST_FLOOR UINT64_C(0x100000000)

static _Thread_local const struct emu_arm64_active_call* active;

void emu_arm64_hostcall_push(struct emu_arm64_active_call* call)
{
	call->previous = active;
	active = call;
}

void emu_arm64_hostcall_pop(const struct emu_arm64_active_call* call)
{
	active = call->previous;
}

const struct emu_arm64_active_call* emu_arm64_hostcall_active(void)
{
	return active;
}

// --- types ---

static const struct emu_hl_type* type_of(const struct emu_hl_library* lib, uint16_t idx)
{
	return &lib->types[idx];
}

static uint32_t host_size(const struct emu_hl_library* lib, uint16_t idx)
{
	return lib->types[idx].size[EMU_HL_ABI_X86_64];
}

static bool is_function_pointer(const struct emu_hl_library* lib, uint16_t idx)
{
	const struct emu_hl_type* t = type_of(lib, idx);
	return t->kind == EMU_HL_POINTER && type_of(lib, t->ref)->kind == EMU_HL_FUNCTION;
}

static uint8_t field_guest_bytes(const struct emu_hl_library* lib, uint32_t field)
{
	return lib->darwin_arm64->field_bytes ? lib->darwin_arm64->field_bytes[field] : 0;
}

// Properties of a type that the conversions ask for again and again, computed once per library.
#define P_DONE 1
#define P_IDENTICAL 2   // the same bytes on both sides (a pointer to it needs no conversion)
#define P_FUNCTIONS 4   // has function pointers in it (not behind a further pointer)

struct type_cache {
	const struct emu_hl_library* lib;
	_Atomic uint8_t* props;
};

static struct type_cache caches[64];
static pthread_mutex_t cache_lock = PTHREAD_MUTEX_INITIALIZER;

static uint8_t compute_props(const struct emu_hl_library* lib, uint16_t idx, unsigned depth)
{
	const struct emu_hl_type* t = type_of(lib, idx);
	const struct emu_hl_type_layout g = lib->darwin_arm64->types[idx];
	if (depth > 24)
		return P_DONE;
	switch (t->kind) {
	case EMU_HL_VOID:
	case EMU_HL_OPAQUE:
	case EMU_HL_FUNCTION:
		return P_DONE | P_IDENTICAL;
	case EMU_HL_POINTER:
		return P_DONE | P_IDENTICAL | (type_of(lib, t->ref)->kind == EMU_HL_FUNCTION ? P_FUNCTIONS : 0);
	case EMU_HL_SINT:
	case EMU_HL_UINT:
	case EMU_HL_FLOAT:
		return P_DONE | (g.size == host_size(lib, idx) ? P_IDENTICAL : 0);
	case EMU_HL_ARRAY: {
		const uint8_t element = compute_props(lib, t->ref, depth + 1);
		const bool same = (element & P_IDENTICAL) && g.size == host_size(lib, idx);
		return P_DONE | (same ? P_IDENTICAL : 0) | (element & P_FUNCTIONS);
	}
	case EMU_HL_STRUCT:
	case EMU_HL_UNION: {
		bool same = g.align && g.size == host_size(lib, idx) && g.align == t->align[EMU_HL_ABI_X86_64];
		uint8_t result = P_DONE;
		for (uint32_t f = t->first; f < t->first + t->count; ++f) {
			const struct emu_hl_field* field = &lib->fields[f];
			const uint8_t inner = field->bits ? (P_DONE | P_IDENTICAL) : compute_props(lib, field->type, depth + 1);
			if (!(inner & P_IDENTICAL) || field_guest_bytes(lib, f) ||
				field->offset_bits[EMU_HL_ABI_X86_64] != lib->darwin_arm64->field_offsets[f])
				same = false;
			result |= inner & P_FUNCTIONS;
		}
		return result | (same ? P_IDENTICAL : 0);
	}
	default:
		return P_DONE;
	}
}

static uint8_t props(const struct emu_hl_library* lib, uint16_t idx)
{
	struct type_cache* cache = NULL;
	for (size_t i = 0; i < sizeof(caches) / sizeof(caches[0]); ++i) {
		const struct emu_hl_library* owner = __atomic_load_n(&caches[i].lib, __ATOMIC_ACQUIRE);
		if (owner == lib) {
			cache = &caches[i];
			break;
		}
		if (!owner) {
			pthread_mutex_lock(&cache_lock);
			if (!caches[i].lib) {
				caches[i].props = calloc(lib->ntypes, 1);
				if (caches[i].props)
					__atomic_store_n(&caches[i].lib, lib, __ATOMIC_RELEASE);
			}
			pthread_mutex_unlock(&cache_lock);
			if (caches[i].lib == lib) {
				cache = &caches[i];
				break;
			}
		}
	}
	if (!cache)
		return compute_props(lib, idx, 0);
	uint8_t value = atomic_load(&cache->props[idx]);
	if (!value) {
		value = compute_props(lib, idx, 0);
		atomic_store(&cache->props[idx], value);
	}
	return value;
}

static bool identical(const struct emu_hl_library* lib, uint16_t idx)
{
	return props(lib, idx) & P_IDENTICAL;
}

// --- classification of the values passed and returned ---

enum value_kind { VK_VOID, VK_INT, VK_FP, VK_AGG };
enum { EB_NONE, EB_INT, EB_SSE };

struct vclass {
	uint8_t kind;
	bool is_signed;
	uint8_t hfa_count;   // Darwin: an aggregate of 1-4 floating-point members of one type, passed in vector registers
	uint8_t hfa_size;
	uint8_t eb[2];       // System V: the class of each eightbyte of an aggregate of up to 16 bytes
	bool memory;         // System V: an aggregate passed and returned in memory
	uint32_t size, align;
	uint16_t type;
};

struct leaves {
	bool ok;
	bool non_fp;
	bool mixed;
	bool unaligned;
	unsigned fp_size;
	unsigned nfp;
	uint8_t eb[2];
};

static void leaf(struct leaves* l, uint32_t offset, uint32_t size, bool fp)
{
	if (!size)
		return;
	if (offset / 8 != (offset + size - 1) / 8)
		l->unaligned = true;
	if (fp) {
		if (l->fp_size && l->fp_size != size)
			l->mixed = true;
		l->fp_size = size;
		l->nfp++;
	} else {
		l->non_fp = true;
	}
	for (uint32_t eb = offset / 8; eb <= (offset + size - 1) / 8 && eb < 2; ++eb) {
		if (!fp)
			l->eb[eb] = EB_INT;
		else if (l->eb[eb] == EB_NONE)
			l->eb[eb] = EB_SSE;
	}
}

static void collect_leaves(const struct emu_hl_library* lib, uint16_t idx, uint32_t base, struct leaves* l,
	unsigned depth)
{
	const struct emu_hl_type* t = type_of(lib, idx);
	if (depth > 16 || base > MAX_VALUE) {
		l->ok = false;
		return;
	}
	switch (t->kind) {
	case EMU_HL_SINT:
	case EMU_HL_UINT:
	case EMU_HL_POINTER:
		leaf(l, base, host_size(lib, idx), false);
		break;
	case EMU_HL_FLOAT:
		if (host_size(lib, idx) != 4 && host_size(lib, idx) != 8)
			l->ok = false;
		leaf(l, base, host_size(lib, idx), true);
		break;
	case EMU_HL_STRUCT:
	case EMU_HL_UNION:
		for (uint32_t f = t->first; f < t->first + t->count; ++f) {
			const struct emu_hl_field* field = &lib->fields[f];
			const uint32_t bits = field->offset_bits[EMU_HL_ABI_X86_64];
			if (field->bits)
				leaf(l, base + bits / 8, (bits % 8 + field->bits + 7) / 8, false);
			else
				collect_leaves(lib, field->type, base + bits / 8, l, depth + 1);
		}
		break;
	case EMU_HL_ARRAY: {
		const uint32_t element = host_size(lib, t->ref);
		if (!element || (uint64_t)element * t->count > MAX_VALUE) {
			l->ok = false;
			break;
		}
		for (uint32_t i = 0; i < t->count; ++i)
			collect_leaves(lib, t->ref, base + i * element, l, depth + 1);
		break;
	}
	default:
		l->ok = false;
		break;
	}
}

static bool classify(const struct emu_hl_library* lib, uint16_t idx, struct vclass* c, const char** why)
{
	const struct emu_hl_type* t = type_of(lib, idx);
	const struct emu_hl_type_layout g = lib->darwin_arm64->types[idx];
	memset(c, 0, sizeof(*c));
	c->type = idx;
	c->size = host_size(lib, idx);
	c->align = t->align[EMU_HL_ABI_X86_64];
	switch (t->kind) {
	case EMU_HL_VOID:
		c->kind = VK_VOID;
		return true;
	case EMU_HL_SINT:
	case EMU_HL_UINT:
		if (g.size != c->size || c->size > 8 || !c->size) {
			*why = "an integer of another size";
			return false;
		}
		c->kind = VK_INT;
		c->is_signed = t->kind == EMU_HL_SINT;
		return true;
	case EMU_HL_POINTER:
		c->kind = VK_INT;
		c->size = c->align = 8;
		return true;
	case EMU_HL_FLOAT:
		if (g.size != c->size || (c->size != 4 && c->size != 8)) {
			*why = "long double";
			return false;
		}
		c->kind = VK_FP;
		return true;
	case EMU_HL_STRUCT:
	case EMU_HL_UNION: {
		if (!identical(lib, idx) || !c->size || c->size > MAX_VALUE) {
			*why = "an aggregate passed by value with another layout";
			return false;
		}
		struct leaves l = { .ok = true };
		collect_leaves(lib, idx, 0, &l, 0);
		if (!l.ok) {
			*why = "an aggregate passed by value with a member that cannot be passed";
			return false;
		}
		c->kind = VK_AGG;
		if (!l.non_fp && !l.mixed && l.nfp >= 1 && l.nfp <= 4 && l.nfp * l.fp_size == c->size) {
			c->hfa_count = l.nfp;
			c->hfa_size = l.fp_size;
		}
		c->memory = c->size > 16 || l.unaligned;
		c->eb[0] = l.eb[0] ? l.eb[0] : EB_INT;
		c->eb[1] = c->size > 8 ? (l.eb[1] ? l.eb[1] : EB_INT) : EB_NONE;
		return true;
	}
	default:
		*why = "a type that cannot be passed by value";
		return false;
	}
}

static const struct emu_hl_ann* find_ann(const struct emu_hl_ann* anns, size_t nanns, unsigned arg, unsigned kind)
{
	for (size_t i = 0; i < nanns; ++i) {
		if (anns[i].arg == arg && anns[i].kind == kind)
			return &anns[i];
	}
	return NULL;
}

bool emu_arm64_hostcall_supported(const struct emu_hl_library* lib, uint16_t fn_type,
	const struct emu_hl_ann* anns, size_t nanns, const char** reason)
{
	const struct emu_hl_type* t = type_of(lib, fn_type);
	struct vclass c;
	const char* why = NULL;
	if (t->kind != EMU_HL_FUNCTION || t->count > MAX_ARGS) {
		*reason = "too many arguments";
		return false;
	}
	if (!classify(lib, t->ref, &c, &why)) {
		*reason = why;
		return false;
	}
	for (uint32_t i = 0; i < t->count; ++i) {
		if (!classify(lib, lib->params[t->first + i], &c, &why) || c.kind == VK_VOID) {
			*reason = why ? why : "a void argument";
			return false;
		}
	}
	if ((t->flags & EMU_HL_F_VARIADIC) && !find_ann(anns, nanns, EMU_HL_VA_ARG, EMU_HL_A_VARARGS)) {
		*reason = "variadic arguments the description does not say how to read";
		return false;
	}
	return true;
}

// --- integers in byte buffers ---

static uint64_t load_int(const void* p, unsigned size, bool is_signed)
{
	uint64_t v = 0;
	memcpy(&v, p, size > 8 ? 8 : size);
	if (size < 8) {
		const unsigned shift = 64 - 8 * size;
		v = is_signed ? (uint64_t)((int64_t)(v << shift) >> shift) : (v << shift) >> shift;
	}
	return v;
}

static void store_int(void* p, unsigned size, uint64_t v)
{
	memcpy(p, &v, size > 8 ? 8 : size);
}

static uintptr_t align_up(uintptr_t v, uintptr_t a)
{
	return a > 1 ? (v + a - 1) & ~(a - 1) : v;
}

// --- the guest's side: Darwin AAPCS64 ---
// Darwin packs scalar stack arguments by their natural size and alignment, puts every variadic argument in an
// eightbyte stack slot, and otherwise follows AAPCS64.

struct darwin_in {
	struct emu_arm64_vm* vm;
	const struct darling_emu_arm64_state* s;
	unsigned ngrn, nsrn;
	uintptr_t nsaa;
	uintptr_t* fault;
};

static int darwin_stack_read(struct darwin_in* d, uintptr_t align, void* out, size_t size, size_t advance)
{
	d->nsaa = align_up(d->nsaa, align);
	if (size && !emu_arm64_vm_read(d->vm, d->nsaa, out, size, false)) {
		*d->fault = d->nsaa;
		return -EFAULT;
	}
	d->nsaa += advance;
	return 0;
}

static int darwin_get(struct darwin_in* d, const struct vclass* c, bool variadic, uint8_t* out)
{
	const struct darling_emu_arm64_state* s = d->s;
	if (variadic) {
		uint64_t slot;
		if (c->kind != VK_AGG || c->size > 16) {
			if (darwin_stack_read(d, 8, &slot, 8, 8) != 0)
				return -EFAULT;
			if (c->kind != VK_AGG) {
				memcpy(out, &slot, c->size);
				return 0;
			}
			if (!emu_arm64_vm_read(d->vm, slot, out, c->size, false)) {
				*d->fault = slot;
				return -EFAULT;
			}
			return 0;
		}
		return darwin_stack_read(d, c->align > 8 ? c->align : 8, out, c->size, align_up(c->size, 8));
	}
	switch (c->kind) {
	case VK_INT:
		if (d->ngrn < 8) {
			memcpy(out, &s->x[d->ngrn++], c->size);
			return 0;
		}
		return darwin_stack_read(d, c->size, out, c->size, c->size);
	case VK_FP:
		if (d->nsrn < 8) {
			memcpy(out, &s->v[d->nsrn++][0], c->size);
			return 0;
		}
		return darwin_stack_read(d, c->size, out, c->size, c->size);
	case VK_AGG:
		if (c->hfa_count) {
			if (d->nsrn + c->hfa_count <= 8) {
				for (unsigned k = 0; k < c->hfa_count; ++k)
					memcpy(out + k * c->hfa_size, &s->v[d->nsrn + k][0], c->hfa_size);
				d->nsrn += c->hfa_count;
				return 0;
			}
			d->nsrn = 8;
			return darwin_stack_read(d, 8, out, c->size, align_up(c->size, 8));
		}
		if (c->size > 16) {
			uint64_t pointer;
			if (d->ngrn < 8)
				pointer = s->x[d->ngrn++];
			else if (darwin_stack_read(d, 8, &pointer, 8, 8) != 0)
				return -EFAULT;
			if (!emu_arm64_vm_read(d->vm, pointer, out, c->size, false)) {
				*d->fault = pointer;
				return -EFAULT;
			}
			return 0;
		} else {
			const unsigned n = (c->size + 7) / 8;
			if (c->align == 16)
				d->ngrn = (d->ngrn + 1) & ~1u;
			if (d->ngrn + n <= 8) {
				uint64_t words[2] = { s->x[d->ngrn], n > 1 ? s->x[d->ngrn + 1] : 0 };
				memcpy(out, words, c->size);
				d->ngrn += n;
				return 0;
			}
			d->ngrn = 8;
			return darwin_stack_read(d, c->align > 8 ? c->align : 8, out, c->size, align_up(c->size, 8));
		}
	default:
		return 0;
	}
}

static void darwin_set_result(struct emu_arm64_vm* vm, struct darling_emu_arm64_state* s, const struct vclass* c,
	const uint8_t* value, uintptr_t* fault, int* error)
{
	switch (c->kind) {
	case VK_INT:
		s->x[0] = load_int(value, c->size, c->is_signed);
		if (c->size < 4)
			s->x[0] = (uint32_t)s->x[0];
		break;
	case VK_FP:
		s->v[0][0] = load_int(value, c->size, false);
		s->v[0][1] = 0;
		break;
	case VK_AGG:
		if (c->hfa_count) {
			for (unsigned k = 0; k < c->hfa_count; ++k) {
				s->v[k][0] = load_int(value + k * c->hfa_size, c->hfa_size, false);
				s->v[k][1] = 0;
			}
		} else if (c->size > 16) {
			if (!emu_arm64_vm_write(vm, s->x[8], value, c->size)) {
				*fault = s->x[8];
				*error = -EFAULT;
			}
		} else {
			uint64_t words[2] = {0, 0};
			memcpy(words, value, c->size);
			s->x[0] = words[0];
			s->x[1] = words[1];
		}
		break;
	default:
		break;
	}
}

// A call into guest code being put together: registers, and the stack arguments and data it points to, which go
// below the caller's stack.
struct darwin_fixup {
	bool in_register;
	unsigned slot;        // register number, or offset in stack[]
	size_t extra;         // offset of the data in extra[]
};

struct emu_arm64_guest_call {
	struct darling_emu_arm64_state s;
	unsigned ngrn, nsrn;
	size_t nsaa;
	uint8_t stack[MAX_STACK * 8];
	size_t nextra;
	uint8_t extra[4096];
	struct darwin_fixup fixups[16];
	unsigned nfixups;
	bool failed;
	bool x8_extra;
	size_t x8_offset;
};

static void darwin_stack_write(struct emu_arm64_guest_call* o, size_t align, const void* data, size_t size,
	size_t advance)
{
	o->nsaa = align_up(o->nsaa, align);
	if (o->nsaa + advance > sizeof(o->stack)) {
		o->failed = true;
		return;
	}
	memcpy(o->stack + o->nsaa, data, size);
	o->nsaa += advance;
}

static bool darwin_extra(struct emu_arm64_guest_call* o, const void* data, size_t size, size_t* offset)
{
	o->nextra = align_up(o->nextra, 16);
	if (o->nextra + size > sizeof(o->extra)) {
		o->failed = true;
		return false;
	}
	*offset = o->nextra;
	if (data)
		memcpy(o->extra + o->nextra, data, size);
	else
		memset(o->extra + o->nextra, 0, size);
	o->nextra += size;
	return true;
}

static void darwin_put(struct emu_arm64_guest_call* o, const struct vclass* c, const uint8_t* value)
{
	switch (c->kind) {
	case VK_INT: {
		const uint64_t v = load_int(value, c->size, c->is_signed);
		if (o->ngrn < 8)
			o->s.x[o->ngrn++] = v;
		else
			darwin_stack_write(o, c->size, value, c->size, c->size);
		break;
	}
	case VK_FP:
		if (o->nsrn < 8) {
			o->s.v[o->nsrn][0] = load_int(value, c->size, false);
			o->s.v[o->nsrn++][1] = 0;
		} else {
			darwin_stack_write(o, c->size, value, c->size, c->size);
		}
		break;
	case VK_AGG:
		if (c->hfa_count) {
			if (o->nsrn + c->hfa_count <= 8) {
				for (unsigned k = 0; k < c->hfa_count; ++k) {
					o->s.v[o->nsrn][0] = load_int(value + k * c->hfa_size, c->hfa_size, false);
					o->s.v[o->nsrn++][1] = 0;
				}
			} else {
				o->nsrn = 8;
				darwin_stack_write(o, 8, value, c->size, align_up(c->size, 8));
			}
		} else if (c->size > 16) {
			size_t offset;
			if (!darwin_extra(o, value, c->size, &offset) || o->nfixups == sizeof(o->fixups) / sizeof(o->fixups[0])) {
				o->failed = true;
				break;
			}
			struct darwin_fixup* fix = &o->fixups[o->nfixups++];
			fix->extra = offset;
			if (o->ngrn < 8) {
				fix->in_register = true;
				fix->slot = o->ngrn++;
			} else {
				const uint64_t zero = 0;
				fix->in_register = false;
				o->nsaa = align_up(o->nsaa, 8);
				fix->slot = o->nsaa;
				darwin_stack_write(o, 8, &zero, 8, 8);
			}
		} else {
			const unsigned n = (c->size + 7) / 8;
			if (c->align == 16)
				o->ngrn = (o->ngrn + 1) & ~1u;
			if (o->ngrn + n <= 8) {
				uint64_t words[2] = {0, 0};
				memcpy(words, value, c->size);
				o->s.x[o->ngrn++] = words[0];
				if (n > 1)
					o->s.x[o->ngrn++] = words[1];
			} else {
				o->ngrn = 8;
				darwin_stack_write(o, c->align > 8 ? c->align : 8, value, c->size, align_up(c->size, 8));
			}
		}
		break;
	default:
		break;
	}
}

// Lays the stack arguments and the data they point to out below the caller's stack and runs guest_fn.
static bool darwin_run(struct emu_arm64_guest_call* o, uintptr_t guest_fn, uintptr_t* extra_base)
{
	const struct emu_arm64_active_call* call = active;
	if (o->failed || !call)
		return false;
	const size_t stack_size = align_up(o->nsaa, 16);
	const size_t total = stack_size + align_up(o->nextra, 16);
	const uintptr_t caller_sp = call->state->sp;
	if (caller_sp < RED_ZONE + total + 4096)
		return false;
	const uintptr_t sp = (caller_sp - RED_ZONE - total) & ~(uintptr_t)15;
	*extra_base = sp + stack_size;
	for (unsigned i = 0; i < o->nfixups; ++i) {
		const uint64_t address = *extra_base + o->fixups[i].extra;
		if (o->fixups[i].in_register)
			o->s.x[o->fixups[i].slot] = address;
		else
			memcpy(o->stack + o->fixups[i].slot, &address, 8);
	}
	if (o->x8_extra)
		o->s.x[8] = *extra_base + o->x8_offset;
	if ((o->nsaa && !emu_arm64_vm_write(call->vm, sp, o->stack, o->nsaa)) ||
		(o->nextra && !emu_arm64_vm_write(call->vm, *extra_base, o->extra, o->nextra)))
		return false;
	struct darling_emu_arm64_state s = *call->state;
	memcpy(s.x, o->s.x, sizeof(s.x));
	memcpy(s.v, o->s.v, sizeof(s.v));
	s.sp = sp;
	s.pc = guest_fn;
	if (!call->run(call->state, &s))
		return false;
	o->s = s;
	return true;
}

// --- the host's side: System V x86_64 ---

struct sysv_out {
	struct emu_arm64_sysv_frame f;
	uint64_t stack[MAX_STACK];
	unsigned ngp, nfp;
	size_t nstack;
	bool failed;
};

static void sysv_stack(struct sysv_out* a, const void* data, size_t size, size_t align)
{
	if (align > 8 && (a->nstack & 1))
		a->nstack++;
	const size_t n = (size + 7) / 8;
	if (a->nstack + n > MAX_STACK) {
		a->failed = true;
		return;
	}
	memset(&a->stack[a->nstack], 0, n * 8);
	memcpy(&a->stack[a->nstack], data, size);
	a->nstack += n;
}

static void sysv_put(struct sysv_out* a, const struct vclass* c, const uint8_t* value)
{
	switch (c->kind) {
	case VK_INT: {
		const uint64_t v = load_int(value, c->size, c->is_signed);
		if (a->ngp < 6)
			a->f.gp[a->ngp++] = v;
		else
			sysv_stack(a, &v, 8, 8);
		break;
	}
	case VK_FP: {
		const uint64_t v = load_int(value, c->size, false);
		if (a->nfp < 8)
			a->f.fp[a->nfp++] = v;
		else
			sysv_stack(a, &v, 8, 8);
		break;
	}
	case VK_AGG: {
		unsigned need_gp = 0, need_fp = 0;
		const unsigned n = c->size > 8 ? 2 : 1;
		for (unsigned i = 0; i < n; ++i)
			*(c->eb[i] == EB_SSE ? &need_fp : &need_gp) += 1;
		if (c->memory || a->ngp + need_gp > 6 || a->nfp + need_fp > 8) {
			sysv_stack(a, value, c->size, c->align);
			break;
		}
		uint64_t words[2] = {0, 0};
		memcpy(words, value, c->size);
		for (unsigned i = 0; i < n; ++i) {
			if (c->eb[i] == EB_SSE)
				a->f.fp[a->nfp++] = words[i];
			else
				a->f.gp[a->ngp++] = words[i];
		}
		break;
	}
	default:
		break;
	}
}

static void sysv_get_result(const struct emu_arm64_sysv_frame* f, const struct vclass* c, uint8_t* out)
{
	switch (c->kind) {
	case VK_INT:
		memcpy(out, &f->rax, c->size);
		break;
	case VK_FP:
		memcpy(out, &f->xmm0, c->size);
		break;
	case VK_AGG:
		if (!c->memory) {
			uint64_t words[2];
			const uint64_t gp[2] = { f->rax, f->rdx }, fp[2] = { f->xmm0, f->xmm1 };
			unsigned ngp = 0, nfp = 0;
			for (unsigned i = 0; i < (c->size > 8 ? 2u : 1u); ++i)
				words[i] = c->eb[i] == EB_SSE ? fp[nfp++] : gp[ngp++];
			memcpy(out, words, c->size);
		}
		// in memory: the callee wrote it into the buffer the hidden pointer named
		break;
	default:
		break;
	}
}

struct sysv_in {
	const struct emu_arm64_sysv_frame* f;
	unsigned ngp, nfp;
	size_t slot;
};

static void sysv_get(struct sysv_in* in, const struct vclass* c, uint8_t* out)
{
	switch (c->kind) {
	case VK_INT: {
		const uint64_t v = in->ngp < 6 ? in->f->gp[in->ngp++] : in->f->stack[in->slot++];
		memcpy(out, &v, c->size);
		break;
	}
	case VK_FP: {
		const uint64_t v = in->nfp < 8 ? in->f->fp[in->nfp++] : in->f->stack[in->slot++];
		memcpy(out, &v, c->size);
		break;
	}
	case VK_AGG: {
		unsigned need_gp = 0, need_fp = 0;
		const unsigned n = c->size > 8 ? 2 : 1;
		for (unsigned i = 0; i < n; ++i)
			*(c->eb[i] == EB_SSE ? &need_fp : &need_gp) += 1;
		if (c->memory || in->ngp + need_gp > 6 || in->nfp + need_fp > 8) {
			if (c->align > 8 && (in->slot & 1))
				in->slot++;
			memcpy(out, &in->f->stack[in->slot], c->size);
			in->slot += (c->size + 7) / 8;
			break;
		}
		uint64_t words[2];
		for (unsigned i = 0; i < n; ++i)
			words[i] = c->eb[i] == EB_SSE ? in->f->fp[in->nfp++] : in->f->gp[in->ngp++];
		memcpy(out, words, c->size);
		break;
	}
	default:
		break;
	}
}

static void sysv_set_result(struct emu_arm64_sysv_frame* f, const struct vclass* c, const uint8_t* value,
	void* hidden)
{
	switch (c->kind) {
	case VK_INT:
		f->rax = load_int(value, c->size, c->is_signed);
		break;
	case VK_FP:
		f->xmm0 = load_int(value, c->size, false);
		break;
	case VK_AGG:
		if (c->memory) {
			memcpy(hidden, value, c->size);
			f->rax = (uintptr_t)hidden;
		} else {
			uint64_t words[2] = {0, 0};
			uint64_t* gp[2] = { &f->rax, &f->rdx };
			uint64_t* fp[2] = { &f->xmm0, &f->xmm1 };
			unsigned ngp = 0, nfp = 0;
			memcpy(words, value, c->size);
			for (unsigned i = 0; i < (c->size > 8 ? 2u : 1u); ++i)
				*(c->eb[i] == EB_SSE ? fp[nfp++] : gp[ngp++]) = words[i];
		}
		break;
	default:
		break;
	}
}

// --- callbacks: host function pointers that run guest functions ---

struct callback {
	uintptr_t guest_fn;
	const struct emu_hl_library* lib;
	int type;
};

#define CB_STUB_SIZE 32
#define CB_PAGE_SIZE 4096
#define CB_PER_PAGE (CB_PAGE_SIZE / CB_STUB_SIZE)
#define CB_MAX 16384

void emu_arm64_callback_dispatch(struct callback* cb, struct emu_arm64_sysv_frame* f)
	__attribute__((visibility("hidden")));
extern const char emu_arm64_callback_entry[] __attribute__((visibility("hidden")));

static struct callback callbacks[CB_MAX];
static uint8_t* cb_pages[CB_MAX / CB_PER_PAGE];
static _Atomic uint32_t ncallbacks;
static pthread_mutex_t cb_lock = PTHREAD_MUTEX_INITIALIZER;

static bool fill_page(unsigned page)
{
	uint8_t* code = mmap(NULL, CB_PAGE_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (code == MAP_FAILED)
		return false;
	for (unsigned i = 0; i < CB_PER_PAGE; ++i) {
		uint8_t* stub = code + i * CB_STUB_SIZE;
		const uint64_t context = (uintptr_t)&callbacks[page * CB_PER_PAGE + i];
		const uint64_t entry = (uintptr_t)emu_arm64_callback_entry;
		stub[0] = 0x49; stub[1] = 0xba;                       // movabs $context, %r10
		memcpy(stub + 2, &context, 8);
		stub[10] = 0x49; stub[11] = 0xbb;                     // movabs $entry, %r11
		memcpy(stub + 12, &entry, 8);
		stub[20] = 0x41; stub[21] = 0xff; stub[22] = 0xe3;    // jmp *%r11
		memset(stub + 23, 0xcc, CB_STUB_SIZE - 23);
	}
	if (mprotect(code, CB_PAGE_SIZE, PROT_READ | PROT_EXEC) != 0) {
		munmap(code, CB_PAGE_SIZE);
		return false;
	}
	cb_pages[page] = code;
	return true;
}

void* emu_arm64_callback_for(const struct emu_hl_library* lib, int fn_type, uintptr_t guest_fn)
{
	if (lib && fn_type >= 0) {
		const char* why;
		if (!emu_arm64_hostcall_supported(lib, (uint16_t)fn_type, NULL, 0, &why) ||
			(type_of(lib, (uint16_t)fn_type)->flags & EMU_HL_F_VARIADIC)) {
			// Not exact for this type: the registers in order are right for most callbacks.
			lib = NULL;
		}
	}
	if (!lib)
		fn_type = -1;
	pthread_mutex_lock(&cb_lock);
	const uint32_t n = ncallbacks;
	for (uint32_t i = 0; i < n; ++i) {
		if (callbacks[i].guest_fn == guest_fn && callbacks[i].lib == lib && callbacks[i].type == fn_type) {
			pthread_mutex_unlock(&cb_lock);
			return cb_pages[i / CB_PER_PAGE] + (i % CB_PER_PAGE) * CB_STUB_SIZE;
		}
	}
	void* stub = NULL;
	if (n < CB_MAX && (cb_pages[n / CB_PER_PAGE] || fill_page(n / CB_PER_PAGE))) {
		callbacks[n] = (struct callback){ guest_fn, lib, fn_type };
		atomic_store(&ncallbacks, n + 1);
		stub = cb_pages[n / CB_PER_PAGE] + (n % CB_PER_PAGE) * CB_STUB_SIZE;
	}
	pthread_mutex_unlock(&cb_lock);
	return stub;
}

uintptr_t emu_arm64_callback_guest(const void* host_fn)
{
	const uint32_t n = atomic_load(&ncallbacks);
	for (uint32_t page = 0; page * CB_PER_PAGE < n; ++page) {
		const uintptr_t start = (uintptr_t)cb_pages[page];
		const uintptr_t offset = (uintptr_t)host_fn - start;
		if (start && offset < CB_PAGE_SIZE && offset % CB_STUB_SIZE == 0) {
			const uint32_t index = page * CB_PER_PAGE + offset / CB_STUB_SIZE;
			return index < n ? callbacks[index].guest_fn : 0;
		}
	}
	return 0;
}

// --- host function pointers the guest holds ---

struct host_function {
	const void* address;
	const struct emu_hl_library* lib;   // NULL: of unknown type
	const struct emu_hl_func* func;     // the description of an exported function, for its annotations
	uint16_t type;
};

#define HOST_FUNCTIONS 4096
static struct host_function host_functions[HOST_FUNCTIONS];
static pthread_mutex_t hf_lock = PTHREAD_MUTEX_INITIALIZER;

static void note(const void* host_fn, const struct emu_hl_library* lib, const struct emu_hl_func* func, uint16_t fn_type)
{
	if (!host_fn)
		return;
	pthread_mutex_lock(&hf_lock);
	size_t i = ((uintptr_t)host_fn >> 4) % HOST_FUNCTIONS;
	for (size_t probe = 0; probe < HOST_FUNCTIONS; ++probe, i = (i + 1) % HOST_FUNCTIONS) {
		if (!host_functions[i].address || host_functions[i].address == host_fn) {
			host_functions[i] = (struct host_function){ host_fn, lib, func, fn_type };
			break;
		}
	}
	pthread_mutex_unlock(&hf_lock);
}

void emu_arm64_host_function_note(const void* host_fn, const struct emu_hl_library* lib, uint16_t fn_type)
{
	note(host_fn, lib, NULL, fn_type);
}

static bool host_function_type(const void* host_fn, const struct emu_hl_library** lib,
	const struct emu_hl_func** func, uint16_t* type)
{
	bool found = false;
	pthread_mutex_lock(&hf_lock);
	size_t i = ((uintptr_t)host_fn >> 4) % HOST_FUNCTIONS;
	for (size_t probe = 0; probe < HOST_FUNCTIONS && host_functions[i].address; ++probe, i = (i + 1) % HOST_FUNCTIONS) {
		if (host_functions[i].address == host_fn) {
			*lib = host_functions[i].lib;
			*func = host_functions[i].func;
			*type = host_functions[i].type;
			found = true;
			break;
		}
	}
	pthread_mutex_unlock(&hf_lock);
	return found;
}

// --- struct copies: the host's view of guest data that needs one ---

static bool in_guest(struct emu_arm64_vm* vm, uintptr_t address, size_t size)
{
	return emu_arm64_vm_is_guest(vm, address, size ? size : 1);
}

// A function pointer from the guest, for the host: a guest function gets a host stub.
static uint64_t function_to_host(struct emu_arm64_vm* vm, const struct emu_hl_library* lib, uint16_t pointer_type,
	uint64_t value)
{
	if (!value || !emu_arm64_vm_access(vm, value, 4, PROT_EXEC))
		return value;
	void* stub = emu_arm64_callback_for(lib, type_of(lib, pointer_type)->ref, value);
	return stub ? (uintptr_t)stub : value;
}

// A function type without parameters or result: what the GetProcAddress functions (eglGetProcAddress(),
// glXGetProcAddress()) declare for every function they give, which the caller casts to the function's real type.
static bool placeholder_function(const struct emu_hl_library* lib, uint16_t fn_type)
{
	const struct emu_hl_type* fn = type_of(lib, fn_type);
	return fn->kind == EMU_HL_FUNCTION && fn->count == 0 && !(fn->flags & EMU_HL_F_VARIADIC) &&
		type_of(lib, fn->ref)->kind == EMU_HL_VOID;
}

// A function pointer from the host, for the guest: a stub of ours goes back to its guest function, and a host
// function is noted with its type. A function of the placeholder type is not noted: called by that type it would
// get no arguments and give no result. A call through it finds the function's own type by its symbol, as for any
// other host function the guest branches to (emu_arm64_hostcall_enter_host()).
static uint64_t function_to_guest(const struct emu_hl_library* lib, uint16_t pointer_type, uint64_t value)
{
	if (!value)
		return 0;
	const uintptr_t guest = emu_arm64_callback_guest((const void*)(uintptr_t)value);
	if (guest)
		return guest;
	const uint16_t fn_type = type_of(lib, pointer_type)->ref;
	if (!placeholder_function(lib, fn_type))
		emu_arm64_host_function_note((const void*)(uintptr_t)value, lib, fn_type);
	return value;
}

// Converts count objects of type idx from the guest's layout (g) to the host's (h), or back.
static void convert(struct emu_arm64_vm* vm, const struct emu_hl_library* lib, uint16_t idx, uint8_t* g, uint8_t* h,
	uint32_t count, bool to_host, unsigned depth)
{
	const struct emu_hl_type* t = type_of(lib, idx);
	const uint32_t gs = lib->darwin_arm64->types[idx].size, hs = host_size(lib, idx);
	const uint8_t p = props(lib, idx);
	if ((p & P_IDENTICAL) && !(p & P_FUNCTIONS)) {
		if (to_host)
			memcpy(h, g, (size_t)hs * count);
		else
			memcpy(g, h, (size_t)hs * count);
		return;
	}
	for (uint32_t n = 0; n < count; ++n, g += gs, h += hs) {
		if (depth > 16)
			return;
		switch (t->kind) {
		case EMU_HL_POINTER: {
			uint64_t v;
			if (to_host) {
				memcpy(&v, g, 8);
				v = is_function_pointer(lib, idx) ? function_to_host(vm, lib, idx, v) : v;
				memcpy(h, &v, 8);
			} else {
				memcpy(&v, h, 8);
				v = is_function_pointer(lib, idx) ? function_to_guest(lib, idx, v) : v;
				memcpy(g, &v, 8);
			}
			break;
		}
		case EMU_HL_ARRAY:
			convert(vm, lib, t->ref, g, h, t->count, to_host, depth + 1);
			break;
		case EMU_HL_STRUCT:
		case EMU_HL_UNION:
			if (t->kind == EMU_HL_UNION && !(p & P_FUNCTIONS)) {
				const uint32_t size = gs < hs ? gs : hs;
				if (to_host)
					memcpy(h, g, size);
				else
					memcpy(g, h, size);
				break;
			}
			for (uint32_t f = t->first; f < t->first + t->count; ++f) {
				const struct emu_hl_field* field = &lib->fields[f];
				const uint32_t go = lib->darwin_arm64->field_offsets[f], ho = field->offset_bits[EMU_HL_ABI_X86_64];
				const uint8_t bytes = field_guest_bytes(lib, f);
				if (field->bits) {
					const uint32_t size = (ho % 8 + field->bits + 7) / 8;
					if (to_host)
						memcpy(h + ho / 8, g + go / 8, size);
					else
						memcpy(g + go / 8, h + ho / 8, size);
				} else if (bytes) {
					const struct emu_hl_type* ft = type_of(lib, field->type);
					const bool is_signed = ft->kind == EMU_HL_SINT;
					if (to_host)
						store_int(h + ho / 8, host_size(lib, field->type), load_int(g + go / 8, bytes, is_signed));
					else
						store_int(g + go / 8, bytes, load_int(h + ho / 8, host_size(lib, field->type), is_signed));
				} else {
					convert(vm, lib, field->type, g + go / 8, h + ho / 8, 1, to_host, depth + 1);
				}
			}
			break;
		default:
			if (to_host)
				memcpy(h, g, hs < gs ? hs : gs);
			else
				memcpy(g, h, hs < gs ? hs : gs);
			break;
		}
	}
}

// A host copy of guest data, for one call or (with function pointers in it) for as long as the host may use it.
struct shadow {
	struct shadow* next;
	uintptr_t guest;
	const struct emu_hl_library* lib;
	uint16_t type;
	uint32_t count;
	bool copy_back;
	bool persistent;
	uint8_t* host;
	uint8_t* staging;   // the guest bytes
};

static struct shadow* persistent_shadows;
static pthread_mutex_t shadow_lock = PTHREAD_MUTEX_INITIALIZER;

static struct shadow* make_shadow(struct emu_arm64_vm* vm, const struct emu_hl_library* lib, uint16_t type,
	uintptr_t guest, uint32_t count, bool read, bool persistent, uintptr_t* fault)
{
	const size_t gs = (size_t)lib->darwin_arm64->types[type].size * count;
	const size_t hs = (size_t)host_size(lib, type) * count;
	if (!gs || !hs || count > (1u << 20)) {
		*fault = guest;
		return NULL;
	}
	struct shadow* s = NULL;
	if (persistent) {
		pthread_mutex_lock(&shadow_lock);
		for (s = persistent_shadows; s; s = s->next) {
			if (s->guest == guest && s->lib == lib && s->type == type && s->count == count)
				break;
		}
		pthread_mutex_unlock(&shadow_lock);
	}
	const bool fresh = !s;
	if (fresh) {
		s = calloc(1, sizeof(*s) + hs + gs + 16);
		if (!s)
			return NULL;
		s->host = (uint8_t*)align_up((uintptr_t)(s + 1), 16);
		s->staging = s->host + hs;
		s->guest = guest;
		s->lib = lib;
		s->type = type;
		s->count = count;
		s->persistent = persistent;
	}
	if (read) {
		if (!emu_arm64_vm_read(vm, guest, s->staging, gs, false)) {
			*fault = guest;
			if (fresh)
				free(s);
			return NULL;
		}
		convert(vm, lib, type, s->staging, s->host, count, true, 0);
	}
	if (persistent && fresh) {
		pthread_mutex_lock(&shadow_lock);
		s->next = persistent_shadows;
		persistent_shadows = s;
		pthread_mutex_unlock(&shadow_lock);
	}
	return s;
}

static bool shadow_back(struct emu_arm64_vm* vm, struct shadow* s, uintptr_t* fault)
{
	const size_t gs = (size_t)s->lib->darwin_arm64->types[s->type].size * s->count;
	convert(vm, s->lib, s->type, s->staging, s->host, s->count, false, 0);
	if (!emu_arm64_vm_write(vm, s->guest, s->staging, gs)) {
		*fault = s->guest;
		return false;
	}
	return true;
}

// --- guest calls of host functions ---

// A guest function in a field of a host object, which has a host stub in its place while the host is called.
struct lent_function {
	uint64_t* field;
	uint64_t guest;
	uint64_t stub;
	uintptr_t object;
	uintptr_t holder;   // where the pointer to the object is, if the host was given the address of that; or 0
};

#define MAX_LENT 32

struct call_state {
	struct shadow* temporary[MAX_ARGS];
	unsigned ntemporary;
	struct shadow* back[MAX_ARGS];
	unsigned nback;
	bool host_objects;    // the guest writes to the library's own objects
	bool frees_object;    // the function frees the object it is given
	struct lent_function lent[MAX_LENT];
	unsigned nlent;
};

static uint32_t pointer_count(const struct emu_hl_ann* anns, size_t nanns, unsigned arg, const uint64_t* args,
	unsigned nargs)
{
	const struct emu_hl_ann* a = find_ann(anns, nanns, arg, EMU_HL_A_COUNT_CONST);
	if (a)
		return a->value;
	uint64_t count = 0;
	bool any = false;
	for (size_t i = 0; i < nanns; ++i) {
		if (anns[i].arg == arg && anns[i].kind == EMU_HL_A_COUNT_ARG && anns[i].value >= 1 && anns[i].value <= nargs) {
			count = any ? count * args[anns[i].value - 1] : args[anns[i].value - 1];
			any = true;
		}
	}
	return any ? (count > UINT32_MAX ? UINT32_MAX : (uint32_t)count) : 1;
}

// FFmpeg's objects are the host's, and the guest writes to their fields itself, callbacks as well (get_buffer2 of a
// codec context, interrupt_callback and io_open of a format context). The host cannot call a guest function by its
// address, so for the time of a call to which the object is passed those fields have host stubs. Then the guest's
// functions are put back, as the guest may read the field. What FFmpeg copied from the field meanwhile (the codec
// contexts of its threads) keeps the stub. A guest function sees the stub in the field if it is called back.
// Only the object that is passed is seen to, not others it points to.
static void lend_functions(struct emu_arm64_vm* vm, const struct emu_hl_library* lib, uint16_t type, uint8_t* data,
	uintptr_t object, uintptr_t holder, struct call_state* cs)
{
	const struct emu_hl_type* t = type_of(lib, type);
	if (!(props(lib, type) & P_FUNCTIONS))
		return;
	if (t->kind == EMU_HL_ARRAY) {
		for (uint32_t i = 0; i < t->count; ++i)
			lend_functions(vm, lib, t->ref, data + (size_t)i * host_size(lib, t->ref), object, holder, cs);
	} else if (t->kind == EMU_HL_STRUCT) {
		for (uint32_t f = t->first; f < t->first + t->count; ++f) {
			if (!lib->fields[f].bits)
				lend_functions(vm, lib, lib->fields[f].type, data + lib->fields[f].offset_bits[EMU_HL_ABI_X86_64] / 8,
					object, holder, cs);
		}
	} else if (t->kind == EMU_HL_POINTER) {
		uint64_t* field = (uint64_t*)data;
		const uint64_t guest = *field;
		if (!guest || !in_guest(vm, guest, 4))
			return;
		const uint64_t stub = function_to_host(vm, lib, type, guest);
		if (stub == guest)
			return;
		*field = stub;
		if (!cs->frees_object && cs->nlent < MAX_LENT)
			cs->lent[cs->nlent++] = (struct lent_function){ field, guest, stub, object, holder };
	}
}

static void lend_argument(struct emu_arm64_vm* vm, const struct emu_hl_library* lib, uint16_t pointee, uintptr_t value,
	struct call_state* cs)
{
	uintptr_t object = value, holder = 0;
	if (type_of(lib, pointee)->kind == EMU_HL_POINTER) {
		// the address of a pointer to the object (avformat_open_input(), avcodec_free_context())
		pointee = type_of(lib, pointee)->ref;
		holder = value;
		if (type_of(lib, pointee)->kind != EMU_HL_STRUCT || !(props(lib, pointee) & P_FUNCTIONS) ||
			!emu_arm64_vm_read(vm, holder, &object, sizeof(object), false))
			return;
	}
	const uint8_t p = props(lib, pointee);
	if (object && type_of(lib, pointee)->kind == EMU_HL_STRUCT && (p & P_FUNCTIONS) && (p & P_IDENTICAL) &&
		!in_guest(vm, object, 1))
		lend_functions(vm, lib, pointee, (uint8_t*)object, object, holder, cs);
}

static void lent_functions_back(struct emu_arm64_vm* vm, const struct call_state* cs)
{
	for (unsigned i = 0; i < cs->nlent; ++i) {
		const struct lent_function* l = &cs->lent[i];
		uintptr_t object;
		// The function cleared the pointer to the object when it freed the object.
		if (l->holder && (!emu_arm64_vm_read(vm, l->holder, &object, sizeof(object), false) || object != l->object))
			continue;
		if (*l->field == l->stub)
			*l->field = l->guest;
	}
}

static void host_objects(const struct emu_hl_library* lib, const struct emu_hl_func* func, struct call_state* cs)
{
	static const char* const frees[] = { "avformat_free_context", "avio_close", "avio_close_dyn_buf" };
	if (strcmp(lib->name, "ffmpeg") != 0)
		return;
	cs->host_objects = true;
	for (size_t i = 0; func && i < sizeof(frees) / sizeof(*frees); ++i)
		cs->frees_object |= !strcmp(emu_hl_name(lib, func->name), frees[i]);
}

// A pointer argument from the guest: the host gets it as it is, or a copy of what it points to if that has another
// layout or function pointers in it.
static int pointer_in(struct emu_arm64_vm* vm, const struct emu_hl_library* lib, uint16_t pointer_type,
	const struct emu_hl_ann* anns, size_t nanns, unsigned arg, const uint64_t* args, unsigned nargs, uint64_t* value,
	struct call_state* cs, uintptr_t* fault)
{
	const struct emu_hl_type* t = type_of(lib, pointer_type);
	const uint16_t pointee = t->ref;
	const struct emu_hl_type* pt = type_of(lib, pointee);
	if (!*value)
		return 0;
	if (pt->kind == EMU_HL_FUNCTION) {
		*value = function_to_host(vm, lib, pointer_type, *value);
		return 0;
	}
	if (find_ann(anns, nanns, arg, EMU_HL_A_ASIS))
		return 0;
	if (cs->host_objects)
		lend_argument(vm, lib, pointee, *value, cs);
	const uint8_t p = props(lib, pointee);
	if ((p & P_IDENTICAL) && !(p & P_FUNCTIONS))
		return 0;
	if (pt->kind != EMU_HL_STRUCT && pt->kind != EMU_HL_UNION && pt->kind != EMU_HL_ARRAY)
		return 0;
	const uint32_t count = pointer_count(anns, nanns, arg, args, nargs);
	if (!count || !in_guest(vm, *value, lib->darwin_arm64->types[pointee].size))
		return 0;
	const bool out_only = find_ann(anns, nanns, arg, EMU_HL_A_OUT) != NULL;
	const bool in_only = find_ann(anns, nanns, arg, EMU_HL_A_IN) != NULL || (t->flags & EMU_HL_F_CONST);
	// The host may keep a struct of function pointers it is given (a table of callbacks): its copy stays.
	const bool persistent = (p & P_FUNCTIONS) != 0;
	struct shadow* s = make_shadow(vm, lib, pointee, *value, count, !out_only, persistent, fault);
	if (!s)
		return -EFAULT;
	if (!persistent && cs->ntemporary < MAX_ARGS)
		cs->temporary[cs->ntemporary++] = s;
	if (!in_only && cs->nback < MAX_ARGS)
		cs->back[cs->nback++] = s;
	*value = (uintptr_t)s->host;
	return 0;
}

// A function that gives the address of the function its one argument names (eglGetProcAddress(),
// glXGetProcAddress()): its result has the placeholder function type, its one parameter is a string. The function it
// gives is noted with the description of the function of that name, if a library has one: called by the placeholder
// type, or by its registers when its address has no symbol of that name, it would lose its arguments or its result.
static void note_procedure(struct emu_arm64_vm* vm, const struct emu_hl_library* lib, const struct emu_hl_type* fn,
	const uint64_t* named, const uint8_t* result)
{
	const struct emu_hl_type* result_type = type_of(lib, fn->ref);
	if (fn->count != 1 || result_type->kind != EMU_HL_POINTER || !placeholder_function(lib, result_type->ref))
		return;
	const struct emu_hl_type* param = type_of(lib, lib->params[fn->first]);
	if (param->kind != EMU_HL_POINTER || !(type_of(lib, param->ref)->flags & EMU_HL_F_CHAR))
		return;
	uint64_t address;
	memcpy(&address, result, 8);
	char name[256];
	if (!address || emu_arm64_callback_guest((const void*)(uintptr_t)address) ||
		emu_arm64_vm_read_string(vm, named[0], name, sizeof(name)) != 0)
		return;
	const struct emu_hl_library* owner = NULL;
	const struct emu_hl_func* func = emu_hl_find_provider(name, (const void*)(uintptr_t)address, &owner);
	const char* why;
	if (func && owner->darwin_arm64 && !owner->darwin_arm64->unsupported_functions[func - owner->funcs] &&
		emu_arm64_hostcall_supported(owner, func->type, owner->anns + func->ann_first, func->ann_count, &why))
		note((const void*)(uintptr_t)address, owner, func, func->type);
}

// A result that is a string: a char pointer, or one the description calls a string. The host may return one in
// memory the guest cannot see (host memory below the guest's __PAGEZERO ceiling); the guest gets a copy of it then.
static bool string_result(const struct emu_hl_library* lib, uint16_t pointer_type, const struct emu_hl_ann* anns,
	size_t nanns)
{
	return (type_of(lib, type_of(lib, pointer_type)->ref)->flags & EMU_HL_F_CHAR) ||
		find_ann(anns, nanns, 0, EMU_HL_A_STRING);
}

// The host address of a copy made for this call stands for the guest data it copies.
static uint64_t pointer_out(const struct emu_hl_library* lib, uint16_t pointer_type, uint64_t value,
	const struct call_state* cs)
{
	if (is_function_pointer(lib, pointer_type))
		return function_to_guest(lib, pointer_type, value);
	for (unsigned i = 0; i < cs->ntemporary; ++i) {
		if ((uintptr_t)cs->temporary[i]->host == value)
			return cs->temporary[i]->guest;
	}
	for (unsigned i = 0; i < cs->nback; ++i) {
		if ((uintptr_t)cs->back[i]->host == value)
			return cs->back[i]->guest;
	}
	return value;
}

// The conversions of a printf format: 'i' for an integer or pointer, 'd' for a double. false for one it cannot pass.
static bool printf_kinds(const char* format, char* kinds, size_t capacity, size_t* count)
{
	*count = 0;
	for (const char* p = format; *p; ++p) {
		if (*p != '%')
			continue;
		++p;
		if (*p == '%')
			continue;
		while (*p && strchr("-+ #0'I", *p))
			++p;
		if (*p == '*') {
			if (*count == capacity)
				return false;
			kinds[(*count)++] = 'i';
			++p;
		}
		while (*p >= '0' && *p <= '9')
			++p;
		if (*p == '.') {
			++p;
			if (*p == '*') {
				if (*count == capacity)
					return false;
				kinds[(*count)++] = 'i';
				++p;
			}
			while (*p >= '0' && *p <= '9')
				++p;
		}
		bool long_double = false;
		while (*p && strchr("hlLqjzt", *p)) {
			if (*p == 'L')
				long_double = true;
			++p;
		}
		if (!*p)
			return false;
		if (*count == capacity)
			return false;
		if (strchr("diouxXcCsSpn", *p))
			kinds[(*count)++] = 'i';
		else if (strchr("eEfFgGaA", *p) && !long_double)
			kinds[(*count)++] = 'd';
		else
			return false;
	}
	return true;
}

// A va_list from the guest, for a host function that takes one. The arguments of a Darwin ARM64 va_list are one
// 8-byte slot each, in order, integers, pointers and doubles alike, which is how the System V x86-64 convention keeps
// the arguments that did not fit in registers (its overflow area). The host's va_list is set up with every register
// already used, so that the host takes all of them from the guest's slots. The format tells how many slots there are.
bool emu_arm64_hostcall_va_list(struct emu_arm64_vm* vm, uintptr_t format, uintptr_t args,
	struct emu_arm64_sysv_va_list* out)
{
	char text[1024];
	char kinds[MAX_ARGS];
	size_t count;
	if (emu_arm64_vm_read_string(vm, format, text, sizeof(text)) != 0 ||
		!printf_kinds(text, kinds, sizeof(kinds), &count))
		return false;
	if (count && !emu_arm64_vm_access(vm, args, count * 8, PROT_READ))
		return false;
	out->gp_offset = 6 * 8;
	out->fp_offset = 6 * 8 + 8 * 16;
	out->overflow_arg_area = (void*)args;
	out->reg_save_area = NULL;
	return true;
}

// The other way, for a guest function that takes a va_list from the host: the host's arguments, read with the
// format, as Darwin ARM64 va_list slots.
bool emu_arm64_hostcall_darwin_va_list(const char* format, va_list args, uint64_t* slots, size_t capacity)
{
	char kinds[MAX_ARGS];
	size_t count;
	if (!format || !printf_kinds(format, kinds, sizeof(kinds), &count) || count > capacity)
		return false;
	for (size_t i = 0; i < count; ++i) {
		if (kinds[i] == 'd') {
			const double value = va_arg(args, double);
			memcpy(&slots[i], &value, sizeof(value));
		} else {
			slots[i] = va_arg(args, uint64_t);
		}
	}
	return true;
}

// The variadic arguments of a host function. Darling's ARM64 code passes them as AAPCS64 on Linux takes them, in
// the argument registers as if they were named, since it calls the same host functions natively on ARM64 hosts
// (where Darwin's stack-only variadic convention would not reach them): they are read on from the named ones.
//
// The values of the Xlib input method attributes whose names end in "Callback" are XIMCallback structs (the Xlib
// specification, section 13.5), which have a guest function pointer in them: the host gets a copy with a host stub.
static int read_variadic(struct emu_arm64_vm* vm, const struct emu_hl_library* lib, struct darwin_in* d,
	struct sysv_out* a, const struct emu_hl_ann* va, const uint64_t* named, unsigned nnamed, uintptr_t* fault)
{
	const struct vclass word = { .kind = VK_INT, .size = 8, .align = 8 };
	const struct vclass dbl = { .kind = VK_FP, .size = 8, .align = 8 };
	const unsigned kind = va->value & 0xff;
	uint64_t v, name = 0;
	if (kind == EMU_HL_VA_NULLTERM || kind == EMU_HL_VA_PAIRS) {
		const int callback_type = strcmp(lib->name, "X11") == 0 ? emu_hl_type_named(lib, "XIMCallback") : -1;
		for (unsigned n = 0; n < MAX_ARGS; ++n) {
			if (darwin_get(d, &word, false, (uint8_t*)&v) != 0)
				return -EFAULT;
			if (kind == EMU_HL_VA_PAIRS && (n & 1) && callback_type >= 0 && v && name) {
				char attribute[64];
				const size_t length = emu_arm64_vm_read_string(vm, name, attribute, sizeof(attribute)) == 0 ?
					strlen(attribute) : 0;
				if (length > 8 && strcmp(attribute + length - 8, "Callback") == 0 && in_guest(vm, v, 16)) {
					struct shadow* s = make_shadow(vm, lib, (uint16_t)callback_type, v, 1, true, true, fault);
					if (!s)
						return -EFAULT;
					v = (uintptr_t)s->host;
				}
			}
			sysv_put(a, &word, (const uint8_t*)&v);
			if (!v && (kind == EMU_HL_VA_NULLTERM || !(n & 1)))
				return 0;
			name = v;
		}
		return -ENOSYS;
	}
	if (kind == EMU_HL_VA_REGISTERS) {
		// Which arguments there are is the function's business: it finds each one where a System V caller puts it,
		// so all the registers they can be in are passed on.
		for (unsigned i = 0; i < 2 * (va->value >> 8); ++i) {
			const struct vclass* c = i < va->value >> 8 ? &word : &dbl;
			if (darwin_get(d, c, false, (uint8_t*)&v) != 0)
				return -EFAULT;
			sysv_put(a, c, (const uint8_t*)&v);
		}
		return 0;
	}
	const unsigned format_arg = va->value >> 8;
	if (kind != EMU_HL_VA_PRINTF || !format_arg || format_arg > nnamed)
		return -ENOSYS;
	char format[1024];
	char kinds[MAX_ARGS];
	size_t count;
	if (emu_arm64_vm_read_string(vm, named[format_arg - 1], format, sizeof(format)) != 0 ||
		!printf_kinds(format, kinds, sizeof(kinds), &count))
		return -ENOSYS;
	for (size_t i = 0; i < count; ++i) {
		const struct vclass* c = kinds[i] == 'd' ? &dbl : &word;
		if (darwin_get(d, c, false, (uint8_t*)&v) != 0)
			return -EFAULT;
		sysv_put(a, c, (const uint8_t*)&v);
	}
	return 0;
}

// The guest's FILE is its C library's, which the host's stdio cannot use; what the function writes goes to the file
// descriptor the FILE writes to. Darwin's struct __sFILE (<_stdio.h>) has the descriptor as the short _file after the
// buffer pointer, two ints and the short flags. The guest's buffered output is not flushed first.
#define DARWIN_FILE_DESCRIPTOR_OFFSET 18

FILE* emu_arm64_hostcall_file(struct emu_arm64_vm* vm, uintptr_t guest, uintptr_t* fault_address, int* error)
{
	int16_t descriptor;
	*error = 0;
	if (!emu_arm64_vm_read(vm, guest + DARWIN_FILE_DESCRIPTOR_OFFSET, &descriptor, sizeof(descriptor), false)) {
		*fault_address = guest;
		*error = -EFAULT;
		return NULL;
	}
	const int copy = descriptor >= 0 ? dup(descriptor) : -1;
	FILE* file = copy >= 0 ? fdopen(copy, "w") : NULL;
	if (!file && copy >= 0)
		close(copy);
	return file;
}

int emu_arm64_hostcall_invoke(struct emu_arm64_vm* vm, struct darling_emu_arm64_state* state,
	const struct emu_hl_library* lib, const struct emu_hl_func* func, uint16_t fn_type, const struct emu_hl_ann* anns,
	size_t nanns, const void* target, uintptr_t* fault_address)
{
	const struct emu_hl_type* fn = type_of(lib, fn_type);
	const char* why;
	struct vclass rc;
	if (fn->count > MAX_ARGS || !classify(lib, fn->ref, &rc, &why))
		return -ENOSYS;

	struct sysv_out* a = calloc(1, sizeof(*a));
	struct call_state* cs = calloc(1, sizeof(*cs));
	uint8_t* values = calloc(fn->count ? fn->count : 1, MAX_VALUE);
	uint8_t* result = calloc(1, MAX_VALUE + 16);
	struct vclass* classes = calloc(fn->count ? fn->count : 1, sizeof(*classes));
	int error = 0;
	if (!a || !cs || !values || !result || !classes) {
		error = -ENOMEM;
		goto done;
	}
	host_objects(lib, func, cs);
	// The named arguments as the guest passed them, then (with every count argument known) the host's view of them.
	struct darwin_in d = { vm, state, 0, 0, state->sp, fault_address };
	uint64_t named[MAX_ARGS] = {0};
	FILE* file = NULL;
	bool no_file = false;
	for (uint32_t i = 0; i < fn->count && !error; ++i) {
		struct vclass* pc = &classes[i];
		if (!classify(lib, lib->params[fn->first + i], pc, &why) || pc->kind == VK_VOID) {
			error = -ENOSYS;
			break;
		}
		error = darwin_get(&d, pc, false, values + (size_t)i * MAX_VALUE);
		if (!error && pc->kind == VK_INT)
			named[i] = load_int(values + (size_t)i * MAX_VALUE, pc->size, pc->is_signed);
	}
	// A result returned in memory: the hidden first argument.
	if (!error && rc.kind == VK_AGG && rc.memory)
		a->f.gp[a->ngp++] = (uintptr_t)result;
	for (uint32_t i = 0; i < fn->count && !error; ++i) {
		const uint16_t type = lib->params[fn->first + i];
		const struct vclass* pc = &classes[i];
		uint8_t* value = values + (size_t)i * MAX_VALUE;
		const struct emu_hl_ann* size_of = find_ann(anns, nanns, i + 1, EMU_HL_A_SIZEOF);
		if (find_ann(anns, nanns, i + 1, EMU_HL_A_FILE)) {
			// one such argument a function
			file = emu_arm64_hostcall_file(vm, named[i], fault_address, &error);
			no_file = !file;
			memcpy(value, &file, 8);
		} else if (type_of(lib, type)->kind == EMU_HL_POINTER) {
			uint64_t v = named[i];
			error = pointer_in(vm, lib, type, anns, nanns, i + 1, named, fn->count, &v, cs, fault_address);
			memcpy(value, &v, 8);
		} else if (pc->kind == VK_INT && size_of && size_of->value >= 1 && size_of->value <= fn->count) {
			// the size of what another argument points to: the host's size of it
			const struct emu_hl_type* pt = type_of(lib, lib->params[fn->first + size_of->value - 1]);
			if (pt->kind == EMU_HL_POINTER && named[i] == lib->darwin_arm64->types[pt->ref].size)
				store_int(value, pc->size, host_size(lib, pt->ref));
		} else if (pc->kind == VK_AGG && (props(lib, type) & P_FUNCTIONS)) {
			uint8_t copy[MAX_VALUE];
			memcpy(copy, value, pc->size);
			convert(vm, lib, type, copy, value, 1, true, 0);
		}
		if (!error)
			sysv_put(a, pc, value);
	}
	if (!error && (fn->flags & EMU_HL_F_VARIADIC)) {
		const struct emu_hl_ann* va = find_ann(anns, nanns, EMU_HL_VA_ARG, EMU_HL_A_VARARGS);
		error = va ? read_variadic(vm, lib, &d, a, va, named, fn->count, fault_address) : -ENOSYS;
	}
	if (!error && a->failed)
		error = -ENOSYS;
	if (error) {
		lent_functions_back(vm, cs);
		goto done;
	}

	a->f.stack = a->stack;
	a->f.nstack = a->nstack;
	// A FILE without a descriptor (funopen(), open_memstream()): nothing is written, and the result is 0.
	if (!no_file)
		emu_arm64_sysv_call(target, &a->f);

	lent_functions_back(vm, cs);
	for (unsigned i = 0; i < cs->nback; ++i) {
		if (!shadow_back(vm, cs->back[i], fault_address))
			error = -EFAULT;
	}
	sysv_get_result(&a->f, &rc, result);
	if (!error)
		note_procedure(vm, lib, fn, named, result);
	if (rc.kind == VK_INT && type_of(lib, fn->ref)->kind == EMU_HL_POINTER) {
		uint64_t v;
		memcpy(&v, result, 8);
		v = pointer_out(lib, fn->ref, v, cs);
		if (string_result(lib, fn->ref, anns, nanns) && v && !emu_arm64_vm_access(vm, v, 1, PROT_READ))
			v = emu_arm64_hostlib_intern_string(vm, (const char*)(uintptr_t)v);
		memcpy(result, &v, 8);
	}
	if (!error)
		darwin_set_result(vm, state, &rc, result, fault_address, &error);

done:
	if (file)
		fclose(file);
	if (cs) {
		for (unsigned i = 0; i < cs->ntemporary; ++i)
			free(cs->temporary[i]);
	}
	free(cs);
	free(a);
	free(values);
	free(result);
	free(classes);
	return error;
}

void emu_arm64_hostcall_untyped(struct darling_emu_arm64_state* state, const void* target)
{
	struct emu_arm64_sysv_frame f = {0};
	uint64_t stack[2] = { state->x[6], state->x[7] };
	for (unsigned i = 0; i < 6; ++i)
		f.gp[i] = state->x[i];
	for (unsigned i = 0; i < 8; ++i)
		f.fp[i] = state->v[i][0];
	f.stack = stack;
	f.nstack = 2;
	emu_arm64_sysv_call(target, &f);
	state->x[0] = f.rax;
	state->x[1] = f.rdx;
	state->v[0][0] = f.xmm0;
	state->v[0][1] = 0;
	state->v[1][0] = f.xmm1;
	state->v[1][1] = 0;
}

// --- host calls of guest functions ---

void emu_arm64_callback_dispatch(struct callback* cb, struct emu_arm64_sysv_frame* f)
{
	const struct emu_arm64_active_call* call = active;
	if (!call) {
		fprintf(stderr, "mldr: a host library called the ARM64 function %#lx on a thread that runs no ARM64 code\n",
			(unsigned long)cb->guest_fn);
		abort();
	}
	struct emu_arm64_guest_call* o = calloc(1, sizeof(*o));
	if (!o)
		abort();
	if (!cb->lib) {
		for (unsigned i = 0; i < 6; ++i)
			o->s.x[i] = f->gp[i];
		o->s.x[6] = f->stack[0];
		o->s.x[7] = f->stack[1];
		for (unsigned i = 0; i < 8; ++i)
			o->s.v[i][0] = f->fp[i];
		uintptr_t extra;
		if (!darwin_run(o, cb->guest_fn, &extra)) {
			fprintf(stderr, "mldr: the ARM64 callback %#lx failed\n", (unsigned long)cb->guest_fn);
			abort();
		}
		f->rax = o->s.x[0];
		f->rdx = o->s.x[1];
		f->xmm0 = o->s.v[0][0];
		f->xmm1 = o->s.v[1][0];
		free(o);
		return;
	}

	const struct emu_hl_library* lib = cb->lib;
	const struct emu_hl_type* fn = type_of(lib, (uint16_t)cb->type);
	const char* why;
	struct vclass rc, pc;
	struct sysv_in in = { f, 0, 0, 0 };
	classify(lib, fn->ref, &rc, &why);
	void* hidden = rc.kind == VK_AGG && rc.memory ? (void*)(uintptr_t)f->gp[in.ngp++] : NULL;
	struct {
		size_t extra;
		uint8_t* host;
		uint16_t type;
	} back[16];
	unsigned nback = 0;
	uint8_t value[MAX_VALUE];
	for (uint32_t i = 0; i < fn->count; ++i) {
		const uint16_t type = lib->params[fn->first + i];
		classify(lib, type, &pc, &why);
		memset(value, 0, sizeof(value));
		sysv_get(&in, &pc, value);
		if (type_of(lib, type)->kind == EMU_HL_POINTER) {
			uint64_t v;
			memcpy(&v, value, 8);
			const struct emu_hl_type* pt = type_of(lib, type_of(lib, type)->ref);
			if (pt->kind == EMU_HL_FUNCTION) {
				v = function_to_guest(lib, type, v);
			} else if (v && (pt->kind == EMU_HL_STRUCT || pt->kind == EMU_HL_UNION) &&
				!(props(lib, type_of(lib, type)->ref) & P_IDENTICAL) && nback < 16 && o->ngrn < 8 && o->nfixups < 16) {
				// the guest gets a copy in its layout below its stack, and what it changes there comes back
				const uint16_t pointee = type_of(lib, type)->ref;
				size_t offset;
				if (darwin_extra(o, NULL, lib->darwin_arm64->types[pointee].size, &offset)) {
					convert(NULL, lib, pointee, o->extra + offset, (uint8_t*)(uintptr_t)v, 1, false, 0);
					if (!(type_of(lib, type)->flags & EMU_HL_F_CONST)) {
						back[nback].extra = offset;
						back[nback].host = (uint8_t*)(uintptr_t)v;
						back[nback++].type = pointee;
					}
					o->fixups[o->nfixups++] = (struct darwin_fixup){ true, o->ngrn++, offset };
					continue;
				}
			}
			memcpy(value, &v, 8);
		} else if (pc.kind == VK_AGG && (props(lib, type) & P_FUNCTIONS)) {
			uint8_t copy[MAX_VALUE];
			memcpy(copy, value, pc.size);
			convert(NULL, lib, type, value, copy, 1, false, 0);
		}
		darwin_put(o, &pc, value);
	}
	if (rc.kind == VK_AGG && !rc.hfa_count && rc.size > 16) {
		o->x8_extra = darwin_extra(o, NULL, rc.size, &o->x8_offset);
		if (!o->x8_extra)
			o->failed = true;
	}
	uintptr_t extra;
	if (!darwin_run(o, cb->guest_fn, &extra)) {
		fprintf(stderr, "mldr: the ARM64 callback %#lx failed\n", (unsigned long)cb->guest_fn);
		abort();
	}
	for (unsigned i = 0; i < nback; ++i) {
		uint8_t copy[MAX_VALUE];
		const uint32_t size = lib->darwin_arm64->types[back[i].type].size;
		if (size <= sizeof(copy) && emu_arm64_vm_read(call->vm, extra + back[i].extra, copy, size, false))
			convert(call->vm, lib, back[i].type, copy, back[i].host, 1, true, 0);
	}
	memset(value, 0, sizeof(value));
	switch (rc.kind) {
	case VK_INT:
		memcpy(value, &o->s.x[0], rc.size);
		if (type_of(lib, fn->ref)->kind == EMU_HL_POINTER && is_function_pointer(lib, fn->ref)) {
			uint64_t v = function_to_host(call->vm, lib, fn->ref, o->s.x[0]);
			memcpy(value, &v, 8);
		}
		break;
	case VK_FP:
		memcpy(value, &o->s.v[0][0], rc.size);
		break;
	case VK_AGG:
		if (rc.hfa_count) {
			for (unsigned k = 0; k < rc.hfa_count; ++k)
				memcpy(value + k * rc.hfa_size, &o->s.v[k][0], rc.hfa_size);
		} else if (rc.size > 16) {
			emu_arm64_vm_read(call->vm, extra + o->x8_offset, value, rc.size, false);
		} else {
			uint64_t words[2] = { o->s.x[0], o->s.x[1] };
			memcpy(value, words, rc.size);
		}
		break;
	default:
		break;
	}
	sysv_set_result(f, &rc, value, hidden);
	free(o);
}

// --- guest branches into host code ---

static bool own_object(const void* base)
{
	Dl_info self;
	return dladdr((const void*)&own_object, &self) && self.dli_fbase == base;
}

bool emu_arm64_hostcall_enter_host(struct emu_arm64_vm* vm, struct darling_emu_arm64_state* state,
	emu_arm64_hostlib_callback run, uintptr_t target)
{
	if (target < HOST_FLOOR || emu_arm64_vm_is_guest(vm, target, 1))
		return false;
	// a host stub of a guest function: the guest function itself
	const uintptr_t guest = emu_arm64_callback_guest((const void*)target);
	if (guest) {
		state->pc = guest;
		return true;
	}
	const struct emu_hl_library* lib = NULL;
	const struct emu_hl_func* described = NULL;
	uint16_t type = 0;
	if (!host_function_type((const void*)target, &lib, &described, &type)) {
		// Code of a host library: an exported function of a description is called by its type, any other one with
		// the argument registers in order.
		Dl_info info;
		const ElfW(Sym)* sym = NULL;
		if (!dladdr1((const void*)target, &info, (void**)&sym, RTLD_DL_SYMENT) || !info.dli_fname ||
			own_object(info.dli_fbase) || (sym && ELF64_ST_TYPE(sym->st_info) == STT_OBJECT))
			return false;
		lib = NULL;
		if (info.dli_sname && info.dli_saddr == (void*)target) {
			const struct emu_hl_library* owner = NULL;
			const struct emu_hl_func* func = emu_hl_find_provider(info.dli_sname, (const void*)target, &owner);
			const char* why;
			if (func && owner->darwin_arm64 && !owner->darwin_arm64->unsupported_functions[func - owner->funcs] &&
				emu_arm64_hostcall_supported(owner, func->type, owner->anns + func->ann_first, func->ann_count, &why)) {
				lib = owner;
				described = func;
				type = func->type;
			}
		}
		note((const void*)target, lib, described, type);
	}
	struct emu_arm64_active_call call = { vm, state, run, NULL };
	emu_arm64_hostcall_push(&call);
	int error = 0;
	uintptr_t fault = 0;
	if (lib) {
		const struct emu_hl_ann* anns = described ? lib->anns + described->ann_first : NULL;
		const size_t nanns = described ? described->ann_count : 0;
		error = emu_arm64_hostcall_invoke(vm, state, lib, described, type, anns, nanns, (const void*)target, &fault);
	} else {
		emu_arm64_hostcall_untyped(state, (const void*)target);
	}
	emu_arm64_hostcall_pop(&call);
	if (error)
		return false;
	state->pc = state->x[30];
	return true;
}
