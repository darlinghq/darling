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

// Host-library calls of PowerPC programs: the calling convention of Mac OS X on PowerPC, turned into the i386 one that
// the shared dispatcher of the 32-bit guests reads (emu_dlsym32.c, emu_hostlib32.c), and back.
//
// In the PowerPC convention, the arguments are laid out as words of a parameter area 24 bytes into the caller's
// frame: one for each integer, pointer and float, two for each 64-bit integer (the high word first) and double. The
// first eight words are passed in r3 to r10 instead, and the floating-point arguments in f1 to f13 (their words are
// left unused). An integer result is returned in r3 (a 64-bit one in r3 and r4, the high word in r3), a
// floating-point one in f1.

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_ppc.h"
#include "emu_ppc_backend.h"
#include "../emu_dlsym32.h"
#include "../emu_guest_alloc32.h"
#include "../emu_hostlib32.h"
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#define PARAM_AREA_OFFSET 24
#define GPR_ARGS 8
#define FPR_ARGS 13
// how many words of a thunk's arguments are converted: thunks take integers and pointers only, and the input method
// functions take up to 12 name and value pairs
#define THUNK_WORDS 32

struct ppc_args {
	const struct emu_ppc_cpu* cpu;
	uint32_t word;     // the next word of the parameter area
	uint32_t fpr;      // the next floating-point register
};

static uint32_t param_word(const struct ppc_args* a, uint32_t n)
{
	if (n < GPR_ARGS)
		return a->cpu->gpr[3 + n];
	uint32_t v = 0;
	(void)emu_copy_from_guest(&v, (const void*)(uintptr_t)(a->cpu->gpr[1] + PARAM_AREA_OFFSET + 4 * n), 4);
	return __builtin_bswap32(v);
}

// The next argument: an integer or pointer of `words` words (1 or 2), or a floating-point value of `size` bytes, into
// the i386 frame at `out` (as many words as it has there)
static void next_int(struct ppc_args* a, uint32_t words, uint32_t* out)
{
	if (words == 2) {
		out[1] = param_word(a, a->word);       // the high word
		out[0] = param_word(a, a->word + 1);
	} else {
		out[0] = param_word(a, a->word);
	}
	a->word += words;
}

static void next_float(struct ppc_args* a, uint32_t size, uint32_t* out)
{
	double d;
	if (a->fpr < FPR_ARGS) {
		memcpy(&d, &a->cpu->fpr[1 + a->fpr], sizeof(d));
		a->fpr++;
	} else if (size == 4) {
		const uint32_t bits = param_word(a, a->word);
		float f;
		memcpy(&f, &bits, sizeof(f));
		d = f;
	} else {
		const uint64_t bits = (uint64_t)param_word(a, a->word) << 32 | param_word(a, a->word + 1);
		memcpy(&d, &bits, sizeof(d));
	}
	if (size == 4) {
		const float f = (float)d;
		memcpy(out, &f, 4);
	} else {
		memcpy(out, &d, 8);
	}
	a->word += size == 4 ? 1 : 2;
}

// The arguments of a function of a host-library description; how many words they take, or -1
static int described_args(const struct emu_hl_library* lib, uint16_t fn_type, struct ppc_args* a, uint32_t* words)
{
	const struct emu_hl_type* f = &lib->types[fn_type];
	uint32_t n = 0;
	for (uint32_t i = 0; i < f->count; i++) {
		const struct emu_hl_type* t = &lib->types[lib->params[f->first + i]];
		const uint32_t size = t->size[EMU_HL_ABI_PPC32];
		// the words the dispatcher reads for it (emu_hostlib32_call)
		const uint32_t w = size > 4 ? 2 : 1;
		if (n + w > 2 * EMU_DLSYM32_MAX_ARGS || i >= EMU_DLSYM32_MAX_ARGS)
			return -1;
		if (t->kind == EMU_HL_FLOAT && (size == 4 || size == 8))
			next_float(a, size, &words[n]);
		else if (t->kind == EMU_HL_STRUCT || t->kind == EMU_HL_UNION)
			// a struct of words (emu_hostlib32_unsupported): its words in order, not as a 64-bit integer's
			for (uint32_t k = 0; k < w; k++, a->word++)
				words[n + k] = param_word(a, a->word);
		else if (t->kind == EMU_HL_SINT || t->kind == EMU_HL_UINT || t->kind == EMU_HL_POINTER || size <= 8)
			next_int(a, w, &words[n]);
		else
			return -1; // a long double or a struct passed by value, which the dispatcher cannot pass either
		n += w;
	}
	return (int)n;
}

// The arguments of a function with a signature string (emu_dlsym32_sig_valid)
static int signature_args(const char* sig, struct ppc_args* a, uint32_t* words)
{
	uint32_t n = 0;
	for (const char* p = sig + 2; *p; p++) {
		const uint32_t w = (*p == 'q' || *p == 'd') ? 2 : 1;
		if (n + w > 2 * EMU_DLSYM32_MAX_ARGS)
			return -1;
		if (*p == 'f' || *p == 'd')
			next_float(a, w * 4, &words[n]);
		else
			next_int(a, w, &words[n]);
		n += w;
	}
	return (int)n;
}

void emu_ppc_host_call(struct emu_ppc_cpu* cpu, uint32_t slot, uint32_t frame)
{
	struct emu_dlsym32_slot_info info;
	uint32_t words[2 * EMU_DLSYM32_MAX_ARGS];
	struct ppc_args a = { .cpu = cpu };
	int n;
	memset(words, 0, sizeof(words));
	if (!emu_dlsym32_slot_info(slot, &info))
		n = 0; // the dispatcher reports it
	else if (info.hl_lib != NULL)
		n = described_args(info.hl_lib, info.hl_type, &a, words);
	else if (info.sig != NULL)
		n = signature_args(info.sig, &a, words);
	else
		for (n = 0; n < THUNK_WORDS; n++)
			next_int(&a, 1, &words[n]);
	if (n < 0) {
		fprintf(stderr, "mldr: a PowerPC call of a host function with too many arguments\n");
		n = 0;
	}

	// the i386 frame: a return address, then the arguments
	uint32_t i386_frame[1 + 2 * EMU_DLSYM32_MAX_ARGS];
	i386_frame[0] = 0;
	memcpy(&i386_frame[1], words, (size_t)n * 4);
	if (emu_copy_to_guest((void*)(uintptr_t)frame, i386_frame, 4 + (size_t)n * 4) != 0) {
		cpu->gpr[3] = 0;
		return;
	}
	struct emu_i386_state st;
	memset(&st, 0, sizeof(st));
	st.esp = frame;
	if (emu_dlsym32_dispatch(slot, &st) < 0) {
		cpu->gpr[3] = st.eax; // the negative errno
		return;
	}
	if (st.ret_flags & EMU_I386_RET_X87_F64) {
		cpu->fpr[1] = st.fpu_ret_bits;
	} else if (st.ret_flags & EMU_I386_RET_EDX) {
		cpu->gpr[3] = st.edx;
		cpu->gpr[4] = st.eax;
	} else {
		cpu->gpr[3] = st.eax;
	}
}

struct emu_hl_guest_result emu_ppc_invoke_guest(const struct emu_hl_guest_call* call)
{
	uint32_t gpr[GPR_ARGS];
	uint64_t fpr[FPR_ARGS];
	uint32_t stack[2 * EMU_DLSYM32_MAX_ARGS];
	size_t nfpr = 0, word = 0, w = 0;
	memset(gpr, 0, sizeof(gpr));
	memset(stack, 0, sizeof(stack));
	for (size_t i = 0; i < call->nargs && w + call->arg_words[i] <= call->nwords; i++) {
		const uint32_t nw = call->arg_words[i];
		uint32_t pw[2]; // the argument's words in the parameter area, the high one first
		if (call->fp_args & (1ull << i)) {
			double d;
			if (nw == 1) {
				float f;
				memcpy(&f, &call->words[w], 4);
				d = f;
				memcpy(&pw[0], &call->words[w], 4);
			} else {
				uint64_t bits = call->words[w] | (uint64_t)call->words[w + 1] << 32;
				memcpy(&d, &bits, sizeof(d));
				pw[0] = (uint32_t)(bits >> 32);
				pw[1] = (uint32_t)bits;
			}
			if (nfpr < FPR_ARGS) {
				memcpy(&fpr[nfpr++], &d, sizeof(d));
				word += nw;
				w += nw;
				continue;
			}
		} else if (nw == 2) {
			pw[0] = call->words[w + 1];
			pw[1] = call->words[w];
		} else {
			pw[0] = call->words[w];
		}
		for (uint32_t k = 0; k < nw; k++, word++) {
			if (word < GPR_ARGS)
				gpr[word] = pw[k];
			else if (word - GPR_ARGS < sizeof(stack) / sizeof(stack[0]))
				stack[word - GPR_ARGS] = pw[k];
		}
		w += nw;
	}
	struct emu_ppc_cpu out;
	emu_ppc_call_guest(call->fn, gpr, word < GPR_ARGS ? word : GPR_ARGS, fpr, nfpr, stack,
		word > GPR_ARGS ? word - GPR_ARGS : 0, &out);
	struct emu_hl_guest_result r = { .integer = call->wide_result ? (uint64_t)out.gpr[3] << 32 | out.gpr[4] : out.gpr[3] };
	if (call->fp_result) {
		memcpy(&r.fp, &out.fpr[1], sizeof(r.fp));
		r.has_fp = true;
	}
	return r;
}
