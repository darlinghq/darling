/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* See classic_ppcmem.h. Sources: Inside Macintosh: Memory (the routines and their C prototypes, MemError). */
#include "classic_ppcmem.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "classic_mem.h"

/* The engine lock around a call: PowerPC code that the program calls runs without it, an init routine of a fragment runs with it */
static const struct classic_glue_env *enter(void)
{
	const struct classic_glue_env *env = classic_mem_installed()->env;

	if (env->host_enter == NULL || env->host_leave == NULL || (env->host_held != NULL && env->host_held(env->call_ctx)))
		return NULL;
	env->host_enter(env->call_ctx);
	return env;
}

static void leave(const struct classic_glue_env *env)
{
	if (env != NULL)
		env->host_leave(env->call_ctx);
}

/* PROC and FUNC define ppc_<name>, which runs the call under the lock */
#define PROC(name, params, call) \
	static void ppc_##name params \
	{ \
		const struct classic_glue_env *locked = enter(); \
\
		call; \
		leave(locked); \
	}
#define FUNC(type, name, params, call) \
	static type ppc_##name params \
	{ \
		const struct classic_glue_env *locked = enter(); \
		type result = call; \
\
		leave(locked); \
		return result; \
	}

FUNC(void *, NewPtr, (int32_t size), classic_NewPtr(size))
FUNC(void *, NewPtrClear, (int32_t size), classic_NewPtrClear(size))
FUNC(void *, NewPtrSys, (int32_t size), classic_NewPtrSys(size))
FUNC(void *, NewPtrSysClear, (int32_t size), classic_NewPtrSysClear(size))
FUNC(void *, NewHandle, (int32_t size), classic_NewHandle(size))
FUNC(void *, NewHandleClear, (int32_t size), classic_NewHandleClear(size))
FUNC(void *, NewHandleSys, (int32_t size), classic_NewHandleSys(size))
FUNC(void *, NewHandleSysClear, (int32_t size), classic_NewHandleSysClear(size))
FUNC(void *, NewEmptyHandle, (void), classic_NewEmptyHandle())
FUNC(void *, TempNewHandle, (int32_t size, int16_t *err), classic_TempNewHandle(size, err))
PROC(DisposePtr, (void *p), classic_DisposePtr(p))
PROC(DisposeHandle, (void *h), classic_DisposeHandle(h))
PROC(SetPtrSize, (void *p, int32_t size), classic_SetPtrSize(p, size))
PROC(SetHandleSize, (void *h, int32_t size), classic_SetHandleSize(h, size))
PROC(ReallocateHandle, (void *h, int32_t size), classic_ReallocateHandle(h, size))
PROC(EmptyHandle, (void *h), classic_EmptyHandle(h))
PROC(HLock, (void *h), classic24_HLock(h))
PROC(HUnlock, (void *h), classic24_HUnlock(h))
PROC(HPurge, (void *h), classic_HPurge(h))
PROC(HNoPurge, (void *h), classic_HNoPurge(h))
PROC(HSetRBit, (void *h), classic24_HSetRBit(h))
PROC(HClrRBit, (void *h), classic24_HClrRBit(h))
PROC(HSetState, (void *h, int8_t state), classic_HSetState(h, state))
FUNC(int8_t, HGetState, (void *h), classic_HGetState(h))
PROC(MoveHHi, (void *h), classic24_MoveHHi(h))
/* MoveHHi, then HLock */
PROC(HLockHi, (void *h), (classic24_MoveHHi(h), classic24_HLock(h)))
FUNC(void *, RecoverHandle, (void *p), classic24_RecoverHandle(p))
FUNC(void *, HandleZone, (void *h), classic_HandleZone(h))
FUNC(void *, PtrZone, (void *p), classic_PtrZone(p))
FUNC(void *, GetZone, (void), classic_GetZone())
PROC(SetZone, (void *zone), classic_SetZone(zone))
FUNC(void *, ApplicationZone, (void), classic_mem_installed()->app_zone)
FUNC(void *, SystemZone, (void), classic_mem_installed()->sys_zone)
FUNC(int32_t, FreeMem, (void), classic_FreeMem())
FUNC(int32_t, MaxBlock, (void), classic_MaxBlock())
FUNC(int32_t, MaxMem, (void *grow), classic_MaxMem(grow))
FUNC(int32_t, CompactMem, (int32_t needed), classic_CompactMem(needed))
PROC(PurgeMem, (int32_t needed), classic_PurgeMem(needed))
PROC(PurgeSpace, (int32_t *total, int32_t *contig), classic_PurgeSpace(total, contig))
PROC(ReserveMem, (int32_t needed), classic24_ReserveMem(needed))
PROC(MoreMasters, (void), classic_MoreMasters())
PROC(MaxApplZone, (void), classic_MaxApplZone())
PROC(SetApplLimit, (void *limit), classic_SetApplLimit(limit))

/* The functions give the size of a block that is none as 0; the traps leave the error in D0, in place of the size */
static int32_t size_or_zero(int32_t size)
{
	return size < 0 ? 0 : size;
}

FUNC(int32_t, GetPtrSize, (void *p), size_or_zero(classic24_GetPtrSize(p)))
FUNC(int32_t, GetHandleSize, (void *h), size_or_zero(classic24_GetHandleSize(h)))

/* The Memory Manager Utilities, which the traps take in registers: a0 and a1 are A0 and A1, size is D0. The handle that comes back in A0 goes to
   made if it is not NULL. */
static int16_t utility(const char *name, const void *a0, const void *a1, int32_t size, uint8_t *made)
{
	const struct classic_glue_env *locked = enter(), *env = classic_mem_installed()->env;
	struct classic_regs regs = { 0 };
	int16_t err;

	cg_set_a(&regs, 0, cg_guest(env, a0));
	cg_set_a(&regs, 1, cg_guest(env, a1));
	cg_set_d(&regs, 0, (uint32_t)size);
	(void)classic_memutil(name, &regs);
	err = (int16_t)cg_d(&regs, 0);
	if (made != NULL && err == 0)
		classic_put32(made, cg_a(&regs, 0));
	leave(locked);
	return err;
}

/* *h, a handle in the caller's memory, becomes the copy's */
static int16_t ppc_HandToHand(uint8_t *h)
{
	return utility("HandToHand", cg_ptr(classic_mem_installed()->env, classic_get32(h)), NULL, 0, h);
}

static int16_t ppc_PtrToHand(const void *p, uint8_t *h, int32_t size)
{
	return utility("PtrToHand", p, NULL, size, h);
}

static int16_t ppc_PtrToXHand(const void *p, void *h, int32_t size)
{
	return utility("PtrToXHand", p, h, size, NULL);
}

static int16_t ppc_HandAndHand(void *from, void *h)
{
	return utility("HandAndHand", from, h, 0, NULL);
}

static int16_t ppc_PtrAndHand(const void *p, void *h, int32_t size)
{
	return utility("PtrAndHand", p, h, size, NULL);
}

#define ROUTINE(name) { #name, (classic_ppcmem_fn)ppc_##name }

static const struct {
	const char *name;
	classic_ppcmem_fn fn;
} routines[] = {
	ROUTINE(NewPtr), ROUTINE(NewPtrClear), ROUTINE(NewPtrSys), ROUTINE(NewPtrSysClear), ROUTINE(NewHandle), ROUTINE(NewHandleClear),
	ROUTINE(NewHandleSys), ROUTINE(NewHandleSysClear), ROUTINE(NewEmptyHandle), ROUTINE(TempNewHandle), ROUTINE(DisposePtr),
	ROUTINE(DisposeHandle), ROUTINE(SetPtrSize), ROUTINE(SetHandleSize), ROUTINE(ReallocateHandle), ROUTINE(EmptyHandle), ROUTINE(HLock),
	ROUTINE(HUnlock), ROUTINE(HPurge), ROUTINE(HNoPurge), ROUTINE(HSetRBit), ROUTINE(HClrRBit), ROUTINE(HSetState), ROUTINE(HGetState),
	ROUTINE(MoveHHi), ROUTINE(HLockHi), ROUTINE(RecoverHandle), ROUTINE(HandleZone), ROUTINE(PtrZone), ROUTINE(GetZone),
	ROUTINE(SetZone), ROUTINE(ApplicationZone), ROUTINE(SystemZone), ROUTINE(FreeMem), ROUTINE(MaxBlock), ROUTINE(MaxMem),
	ROUTINE(CompactMem), ROUTINE(PurgeMem), ROUTINE(PurgeSpace),
	ROUTINE(ReserveMem), ROUTINE(MoreMasters), ROUTINE(MaxApplZone), ROUTINE(SetApplLimit), ROUTINE(GetPtrSize), ROUTINE(GetHandleSize),
	ROUTINE(HandToHand), ROUTINE(PtrToHand), ROUTINE(PtrToXHand), ROUTINE(HandAndHand), ROUTINE(PtrAndHand),
};

classic_ppcmem_fn classic_ppcmem_routine(const char *name)
{
	const struct classic_mem *m = classic_mem_peek();
	size_t i;

	if (m == NULL || m->zone == NULL)
		return NULL;
	for (i = 0; i < sizeof routines / sizeof routines[0]; i++)
		if (strcmp(routines[i].name, name) == 0)
			return routines[i].fn;
	return NULL;
}
