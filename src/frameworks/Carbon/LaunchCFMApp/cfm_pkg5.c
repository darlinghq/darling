/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* InterfaceLib package 5: Memory Manager, virtual memory and caches, OS and Toolbox utilities, traps, Gestalt, Mixed Mode, Segment Loader, Code Fragment Manager.
   Bridge routines (CFM_TOOLBOX_ROUTINE, declared in cfm_pkg5.h, listed in cfm_pkg5_rows.inc). Sources: Inside Macintosh: Memory,
   Operating System Utilities, Processes, Interapplication Communication and PowerPC System Software; Multiversal's definitions (MIT)
   for the signatures. Choices the sources leave open are rows of cfm_pkg5_GUESS.tsv. */
#include <stddef.h>

#include "cfm_pkg5.h"
#include "cfm_upp.h"
#include "classic_toolbox.h"

enum {
	K_NO_ERR = 0,
	K_PARAM_ERR = -50,
	K_MEM_FULL_ERR = -108,
	K_RES_NOT_FOUND = -192,
	K_CANNOT_MAKE_CONTIGUOUS_ERR = -622,
	K_NOT_LOCKED_ERR = -623,
	K_NO_PORT_ERR = -903,
	K_M68K_ISA = 0,
	K_POWERPC_ISA = 1,
	K_SYS_PARAM_SIZE = 20,  /* the SysParmType record */
	K_SP_VALID = 0xA8,
};

static void put_be32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24);
	p[1] = (uint8_t)(v >> 16);
	p[2] = (uint8_t)(v >> 8);
	p[3] = (uint8_t)v;
}

static void os_result(uint32_t *result, int32_t err)
{
	*result = (uint32_t)err;
}

/* Darling's Carbon routine called name, run with the first arguments of the call: 0 if there is none */
static int carbon(const struct cfm_bridge_env *env, const char *name, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *r3)
{
	uint32_t code;

	if (env->tb == NULL || env->tb->carbon == NULL || env->call == NULL || !env->tb->carbon(env->tb->ctx, name, &code))
		return 0;
	*r3 = env->call(env->ctx, code, args);
	return 1;
}

static void set_mem_error(const struct cfm_bridge_env *env, int32_t err)
{
	uint32_t a[CFM_BRIDGE_ARGS] = { (uint32_t)err }, ignored;

	(void)carbon(env, "LMSetMemErr", a, &ignored);
}

/* ---- Memory Manager ---- */

CFM_TOOLBOX_ROUTINE(cfm_tb_identity)
{
	(void)env;
	*result = args[0];
	return NULL;
}

/* InitZone and InitApplZone: the heap is Carbon's, there is nothing to set up (GUESS K5-4) */
CFM_TOOLBOX_ROUTINE(cfm_tb_clear_mem_error)
{
	(void)args; (void)result;
	set_mem_error(env, K_NO_ERR);
	return NULL;
}

/* SetApplBase(startPtr): the heap cannot move, so only the start of the zone it has is accepted (GUESS K5-4) */
CFM_TOOLBOX_ROUTINE(cfm_tb_set_appl_base)
{
	uint32_t zone = env->tb != NULL && env->tb->application_zone != NULL ? env->tb->application_zone(env->tb->ctx) : 0;

	(void)result;
	set_mem_error(env, zone != 0 && args[0] == zone ? K_NO_ERR : K_MEM_FULL_ERR);
	return NULL;
}

/* ---- virtual memory and caches ---- */

/* DeferUserFn(userFunction, argument): no page can be missing, so the function runs at once (GUESS K5-7) */
CFM_TOOLBOX_ROUTINE(cfm_tb_defer_user_fn)
{
	uint32_t proc = args[0], a[CFM_BRIDGE_ARGS] = { args[1] };
	const char *m;

	if (proc == 0) {
		os_result(result, K_PARAM_ERR);
		return NULL;
	}
	if ((m = cfm_tb_upp_to_thunk(env, "DeferUserFn", &proc)) != NULL)
		return m;
	if (env->call == NULL)
		return "DeferUserFn: this environment has no way to call code";
	(void)env->call(env->ctx, proc, a);
	os_result(result, K_NO_ERR);
	return NULL;
}

/* FlushCodeCacheRange(address, count) */
CFM_TOOLBOX_ROUTINE(cfm_tb_flush_code_cache_range)
{
	if (env->host != NULL && env->host->flush != NULL && args[1] != 0)
		env->host->flush(env->host->ctx, args[0], args[1]);
	os_result(result, K_NO_ERR);
	return NULL;
}

/* SwapDataCache, SwapInstructionCache(cacheEnable): the previous state (GUESS K5-5) */
CFM_TOOLBOX_ROUTINE(cfm_tb_swap_cache)
{
	(void)env; (void)args;
	*result = 1;
	return NULL;
}

/* SwapMMUMode(VAR mode): true32b comes back (GUESS K5-6) */
CFM_TOOLBOX_ROUTINE(cfm_tb_swap_mmu_mode)
{
	uint8_t *mode = args[0] != 0 && env->guest != NULL ? env->guest(env->ctx, args[0], 1) : NULL;

	(void)result;
	if (mode != NULL)
		*mode = 1;
	return NULL;
}

/* GetPhysical(VAR addresses, VAR physicalEntryCount) (GUESS K5-3) */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_physical)
{
	uint8_t *count = args[1] != 0 && env->guest != NULL ? env->guest(env->ctx, args[1], 4) : NULL;

	if (count != NULL)
		put_be32(count, 0);
	os_result(result, K_NOT_LOCKED_ERR);
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_lock_memory_contiguous)
{
	(void)env; (void)args;
	os_result(result, K_CANNOT_MAKE_CONTIGUOUS_ERR);
	return NULL;
}

/* ---- Operating System Utilities ---- */

/* GetSysPPtr(): the low-memory copy of the parameter RAM, a block made on the first call (GUESS K5-9) */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_sys_pptr)
{
	static uint32_t sys_param;
	uint32_t a[CFM_BRIDGE_ARGS] = { K_SYS_PARAM_SIZE }, block = 0;
	uint8_t *p;

	(void)args;
	if (sys_param == 0) {
		if (!carbon(env, "NewPtrClear", a, &block) || block == 0 || env->guest == NULL
			|| (p = env->guest(env->ctx, block, K_SYS_PARAM_SIZE)) == NULL)
			return "GetSysPPtr: there is no memory for the parameter RAM record";
		p[0] = K_SP_VALID;
		sys_param = block;
	}
	*result = sys_param;
	return NULL;
}

/* LongMul(a, b, VAR dest): the 64-bit product, high long first */
CFM_TOOLBOX_ROUTINE(cfm_tb_long_mul)
{
	uint64_t product = (uint64_t)((int64_t)(int32_t)args[0] * (int32_t)args[1]);
	uint8_t *dest = env->guest != NULL ? env->guest(env->ctx, args[2], 8) : NULL;

	(void)result;
	if (dest == NULL)
		return "LongMul: the result is not guest memory";
	put_be32(dest, (uint32_t)(product >> 32));
	put_be32(dest + 4, (uint32_t)product);
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_launch_desk_accessory)
{
	(void)env; (void)args;
	os_result(result, K_RES_NOT_FOUND);
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_no_port)
{
	(void)env; (void)args;
	os_result(result, K_NO_PORT_ERR);
	return NULL;
}

/* ---- Trap Manager ---- */

/* The old GetTrapAddress and SetTrapAddress take no table: "any system software routine with the trap number $00 to $4F, $54, or $57
   is drawn from the Operating System dispatch table" (Inside Macintosh: Operating System Utilities, Trap Manager, p. 8-33). The number
   is masked to the old combined table's 512 entries, as the classic layer does (GUESS C20). */
static int old_trap_is_toolbox(uint32_t number)
{
	return !(number <= 0x4F || number == 0x54 || number == 0x57);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_get_trap_address)
{
	uint32_t number = args[0] & 0x1FFu;

	if (env->classic == NULL)
		return "GetTrapAddress: this environment has no classic Toolbox state";
	*result = classic_tb_get_trap_address(env->classic, (uint16_t)number, old_trap_is_toolbox(number));
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_set_trap_address)
{
	uint32_t number = args[1] & 0x1FFu;

	(void)result;
	if (env->classic == NULL)
		return "SetTrapAddress: this environment has no classic Toolbox state";
	classic_tb_set_trap_address(env->classic, args[0], (uint16_t)number, old_trap_is_toolbox(number));
	return NULL;
}

/* ---- Mixed Mode Manager ---- */

static const char *named(const struct cfm_bridge_env *env, const char *routine, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result)
{
	const char *m = NULL;

	switch (cfm_bridge_call_named(env, routine, args, result, &m)) {
	case -1:
		return m;
	case 0:
		return "the routine of the Mixed Mode Manager is missing";
	}
	return NULL;
}

/* CallOSTrapUniversalProc(proc, procInfo, ...): the parameters are passed as CallUniversalProc passes them */
CFM_TOOLBOX_ROUTINE(cfm_tb_call_os_trap_universal_proc)
{
	return named(env, "CallUniversalProc", args, result);
}

/* NewFatRoutineDescriptor(m68kProc, powerPCProc, procInfo) (GUESS K5-15) */
CFM_TOOLBOX_ROUTINE(cfm_tb_new_fat_routine_descriptor)
{
	uint32_t a[CFM_BRIDGE_ARGS] = { args[1] != 0 ? args[1] : args[0], args[2], args[1] != 0 ? K_POWERPC_ISA : K_M68K_ISA };

	return named(env, "NewRoutineDescriptor", a, result);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_get_current_isa)
{
	(void)env; (void)args;
	*result = K_POWERPC_ISA;
	return NULL;
}

/* ---- Gestalt Manager: the selector function of a PowerPC program is a procedure pointer, which Carbon gets as a thunk ---- */

static const char *gestalt_function(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result,
	const char *routine)
{
	uint32_t a[CFM_BRIDGE_ARGS] = { args[0], args[1], args[2] };
	const char *m;

	if ((m = cfm_tb_upp_to_thunk(env, routine, &a[1])) != NULL)
		return m;
	if (!carbon(env, routine, a, result))
		return "Carbon has no Gestalt selector functions";
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_new_gestalt)
{
	return gestalt_function(env, args, result, "NewGestalt");
}

CFM_TOOLBOX_ROUTINE(cfm_tb_replace_gestalt)
{
	return gestalt_function(env, args, result, "ReplaceGestalt");
}
