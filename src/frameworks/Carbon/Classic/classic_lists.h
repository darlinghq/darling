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

/* The standard list definition (the System's 'LDEF' 0): Darling's, for the stub that the resource holds (classic_run.c, serve_standard_ldef) */
void classic_standard_ldef(int16_t message, uint8_t selected, void *rect, uint32_t cell, int16_t offset, int16_t length, void *list);

/* LLastClick: the Cell of Darling's LLastClick as the long the 68k caller takes it (v in the high word) */
int32_t classic_LLastClick(void *list);

/* The environment of the 68k engine the definitions run on */
void classic_lists_bind(const struct classic_glue_env *env);

#endif
