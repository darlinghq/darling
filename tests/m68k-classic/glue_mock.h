/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The record the generated weak stand-ins of the Darling functions (classic_glue_mocks.c, tools/classic-gen/glue.py emit_mocks) keep:
   the last call (function name and its arguments as intptr_t), what a stand-in returns, and what MemError reports. */
#ifndef GLUE_MOCK_H
#define GLUE_MOCK_H

#include <stdint.h>

#define MOCK_ARGS 10
struct classic_mock_call { const char *fn; intptr_t a[MOCK_ARGS]; unsigned calls; };
extern struct classic_mock_call classic_mock_last;
extern intptr_t classic_mock_ret;
extern int16_t classic_mock_memerr;

#endif
