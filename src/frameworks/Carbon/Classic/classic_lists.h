/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The list definitions of a program's 'LDEF' resources, for Darling's LNew (classic_lists.c) */
#ifndef CLASSIC_LISTS_H
#define CLASSIC_LISTS_H

#include <stdint.h>

struct classic_glue_env;

/* The standard list definition (the System's 'LDEF' 0): Darling's, for the stub that the resource holds (classic_run.c, serve_standard_ldef) */
void classic_standard_ldef(int16_t message, uint8_t selected, void *rect, uint32_t cell, int16_t offset, int16_t length, void *list);

/* The environment of the 68k engine the definitions run on; gives Darling's List Manager the resolver of 'LDEF' resources */
void classic_lists_bind(const struct classic_glue_env *env);

#endif
