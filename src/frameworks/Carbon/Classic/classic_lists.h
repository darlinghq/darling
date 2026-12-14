/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* LNew for a 68k program, with the list definitions of its 'LDEF' resources (classic_lists.c) */
#ifndef CLASSIC_LISTS_H
#define CLASSIC_LISTS_H

#include <stdint.h>

struct classic_glue_env;

/* The trap's function: Darling's LNew for the standard definition (theProc 0), else the program's 'LDEF' resource theProc as the list's
   definition. NULL where the list cannot be made, as LNew is. */
void *classic_LNew(void *view, void *bounds, uint32_t cell_size, int16_t proc, void *window, uint8_t draw_it, uint8_t has_grow,
	uint8_t scroll_h, uint8_t scroll_v);

/* The environment of the 68k engine the definitions run on */
void classic_lists_bind(const struct classic_glue_env *env);

#endif
