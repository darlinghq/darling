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

#ifndef _MLDR_EMU_HOST_CALL_H_
#define _MLDR_EMU_HOST_CALL_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct emu_aapcs64_ret { uint64_t x0; uint64_t d0_bits; };

struct emu_aapcs64_ret emu_aapcs64_invoke(const void* fn, const uint64_t gp_regs[8], const uint64_t fp_regs[8],
	const uint64_t* stack_args, size_t n_stack);
// The same call under the SysV x86_64 convention, which has 6 integer argument registers (gp_regs[6] and [7] are
// not used) and returns %rax and %xmm0 in x0 and d0_bits.
struct emu_aapcs64_ret emu_sysv64_invoke(const void* fn, const uint64_t gp_regs[8], const uint64_t fp_regs[8],
	const uint64_t* stack_args, size_t n_stack);

// The host's calling convention for the marshaller: how many integer and floating-point arguments go in registers.
#if defined(__x86_64__)
#define emu_host_invoke emu_sysv64_invoke
#define EMU_HOST_GP_ARG_REGS 6U
#else
#define emu_host_invoke emu_aapcs64_invoke
#define EMU_HOST_GP_ARG_REGS 8U
#endif
#define EMU_HOST_FP_ARG_REGS 8U

#define EMU_HOST_CALL_MAX_ARGS 32U

// A call made of arguments that each fit in one host register or stack slot.
// Guest-specific code converts each argument before adding it, in source order.
struct emu_host_call {
	uint64_t gp[8];
	uint64_t fp[8];
	uint64_t stack[EMU_HOST_CALL_MAX_ARGS];
	size_t ngp;
	size_t nfp;
	size_t nstack;
};

// Starting with a zeroed frame, add at most EMU_HOST_CALL_MAX_ARGS arguments.
static inline void emu_host_call_add(struct emu_host_call* call, bool floating, uint64_t bits)
{
	if (floating && call->nfp < EMU_HOST_FP_ARG_REGS)
		call->fp[call->nfp++] = bits;
	else if (!floating && call->ngp < EMU_HOST_GP_ARG_REGS)
		call->gp[call->ngp++] = bits;
	else
		call->stack[call->nstack++] = bits;
}

static inline struct emu_aapcs64_ret emu_host_call_run(const struct emu_host_call* call, const void* fn)
{
	return emu_host_invoke(fn, call->gp, call->fp, call->stack, call->nstack);
}

#ifdef __cplusplus
}
#endif

#endif // _MLDR_EMU_HOST_CALL_H_
