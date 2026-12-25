/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Toolbox calls that take or give a procedure of a 68k program, or whose 68k record differs from Darling's function (classic_procs.c,
   trap-status.tsv fn=). A procedure argument is the 68k routine's address; a data argument that the routine gets back unchanged (the data of an
   icon getter) is kept as the program's own value. */
#ifndef CLASSIC_PROCS_H
#define CLASSIC_PROCS_H

#include <stdint.h>

struct classic_glue_env;

void classic_procs_bind(const struct classic_glue_env *env);

/* Window Manager. startPt is a Point as the long with its memory image (v in the high word) */
int32_t classic_DragGrayRgn(void *rgn, uint32_t start_pt, void *limit, void *slop, int16_t axis, uint32_t action);
int32_t classic_DragTheRgn(void *rgn, uint32_t start_pt, void *limit, void *slop, int16_t axis, uint32_t action);

/* List Manager */
uint8_t classic_LSearch(void *data, int16_t data_len, void *search_proc, void *cell, void *list);
int32_t classic_LLastClick(void *list);

/* TextEdit */
void classic_TEClick(uint32_t pt, uint8_t extend, void *te);

/* QuickDraw */
void classic_SeedCFill(void *src_bits, void *dst_bits, void *src_rect, void *dst_rect, int16_t seed_h, int16_t seed_v, uint32_t match_proc,
	int32_t match_data);
void classic_CalcCMask(void *src_bits, void *dst_bits, void *src_rect, void *dst_rect, void *seed_rgb, uint32_t match_proc, int32_t match_data);

/* Icon Utilities */
int16_t classic_PlotIconMethod(void *rect, int16_t align, int16_t transform, uint32_t method, void *data);
int16_t classic_ForEachIconDo(void *suite, uint32_t selector, uint32_t action, void *data);
int16_t classic_IconMethodToRgn(void *rgn, void *rect, int16_t align, uint32_t method, void *data);
uint8_t classic_PtInIconMethod(uint32_t test_pt, void *rect, int16_t align, uint32_t method, void *data);
uint8_t classic_RectInIconMethod(void *test_rect, void *rect, int16_t align, uint32_t method, void *data);
int16_t classic_MakeIconCache(void *cache, uint32_t make_icon, void *data);
int16_t classic_GetIconCacheProc(void *cache, void *proc);
int16_t classic_SetIconCacheProc(void *cache, uint32_t proc);
int16_t classic_SetIconCacheData(void *cache, void *data);

/* Apple Event Manager */
int16_t classic_AESend(void *event, void *reply, int32_t send_mode, int16_t priority, int32_t timeout, uint32_t idle_proc,
	uint32_t filter_proc);

/* Process Manager */
int16_t classic_GetFrontProcess(void *psn, int32_t unused);

#endif
