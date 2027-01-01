/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The traps of the Vertical Retrace Manager for the host tests of the glue, which do not link classic_vbl.c. Weak: a test that does link it gets the
   real traps. */
#include "classic_glue.h"
#include "classic_vbl.h"

__attribute__((weak)) void classic_VInstallTrap(const struct classic_glue_env *e, struct classic_regs *r)
{
	cg_set_d(r, 0, 0);
	cg_rts(e, r, 0);
}

__attribute__((weak)) void classic_VRemoveTrap(const struct classic_glue_env *e, struct classic_regs *r)
{
	cg_set_d(r, 0, 0);
	cg_rts(e, r, 0);
}
