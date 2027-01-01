/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* _LongMul on the stack of a trap: see classic_toolutil.h. */
#include "classic_be.h"
#include "classic_toolutil.h"
#include "classic_glue.h"

#define TRAP_LONGMUL 0xA867u
#define LONGMUL_ARGS 12u  /* a, b and the result's address */

int classic_toolutil(const struct classic_glue_env *env, struct classic_regs *regs, uint16_t word)
{
	const uint8_t *sp;
	uint8_t *result;
	int64_t product;

	if (word != TRAP_LONGMUL)
		return 0;
	sp = cg_stack(env, regs);
	result = cg_ptr(env, classic_get32(sp + 4));
	product = (int64_t)(int32_t)classic_get32(sp + 12) * (int64_t)(int32_t)classic_get32(sp + 8);
	if (result != NULL) {
		classic_put32(result, (uint32_t)((uint64_t)product >> 32));
		classic_put32(result + 4, (uint32_t)product);
	}
	cg_rts(env, regs, LONGMUL_ARGS);
	return 1;
}

/* classic_driver.c, which the glue's own host tests do not link */
extern int16_t classic_driver_install(int16_t ref_num) __attribute__((weak));
extern int16_t classic_driver_remove(int16_t ref_num) __attribute__((weak));

/* _DrvrInstall (A0 the driver, D0 the reference number) and _DrvrRemove (D0); the result is in D0. Bit 10 of the trap word
   (DriverInstallReserveMem) asks for the DCE to be allocated low in the heap, which changes nothing here. */
void classic_DrvrInstall(const struct classic_glue_env *e, struct classic_regs *r)
{
	cg_set_d(r, 0, (uint32_t)(int32_t)(classic_driver_install != NULL ? classic_driver_install((int16_t)cg_d(r, 0)) : -21));
	cg_rts(e, r, 0);
}

void classic_DrvrRemove(const struct classic_glue_env *e, struct classic_regs *r)
{
	cg_set_d(r, 0, (uint32_t)(int32_t)(classic_driver_remove != NULL ? classic_driver_remove((int16_t)cg_d(r, 0)) : -21));
	cg_rts(e, r, 0);
}
