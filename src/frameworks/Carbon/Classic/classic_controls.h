/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The control definition functions of an application's resource chain (its 'CDEF' resources): a control whose definition ID is not one
   of the System's gets its drawing, hit testing and disposal from the 68k code of the resource (Macintosh Toolbox Essentials, Control
   Manager, "Defining Your Own Controls"). The routine of a 68k application and of a PowerPC application that has 68k code resources
   (Mixed Mode) is the same: HIToolbox asks the loader this binds, and the code runs through env->call68k. */
#ifndef CLASSIC_CONTROLS_H
#define CLASSIC_CONTROLS_H

struct classic_glue_env;

/* Gives HIToolbox the control definition functions of the application's resource chain, called through env (which must stay valid) */
void classic_controls_bind(const struct classic_glue_env *env);

/* The standard button definition (the System's 'CDEF' 0): Darling's, for the stub that the resource holds (classic_run.c, serve_standard_cdef) */
int32_t classic_standard_cdef(int16_t var_code, void *control, int16_t message, void *param);

#endif
