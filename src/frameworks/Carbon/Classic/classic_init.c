/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
#include "classic_init.h"

#include <stdio.h>

#include "../LaunchCFMApp/cfm_qd.h"
#include "classic_be.h"
#include "classic_late.h"

#ifdef CLASSIC_LATE_BIND
CLASSIC_LATE_VOID(GetQDGlobalsWhite, (void *buf), (buf))
CLASSIC_LATE_VOID(GetQDGlobalsBlack, (void *buf), (buf))
CLASSIC_LATE_VOID(GetQDGlobalsGray, (void *buf), (buf))
CLASSIC_LATE_VOID(GetQDGlobalsLightGray, (void *buf), (buf))
CLASSIC_LATE_VOID(GetQDGlobalsDarkGray, (void *buf), (buf))
CLASSIC_LATE_VOID(GetQDGlobalsArrow, (void *buf), (buf))
CLASSIC_LATE_VOID(GetQDGlobalsScreenBits, (void *buf), (buf))
#else
void GetQDGlobalsWhite(void *p);
void GetQDGlobalsBlack(void *p);
void GetQDGlobalsGray(void *p);
void GetQDGlobalsLightGray(void *p);
void GetQDGlobalsDarkGray(void *p);
void GetQDGlobalsArrow(void *p);
void GetQDGlobalsScreenBits(void *p);
#endif

static struct classic_grafport *bound_gp;
static uint32_t bound_a5;

void classic_init_bind(struct classic_grafport *gp, uint32_t a5)
{
	bound_gp = gp;
	bound_a5 = a5;
}

static uint32_t src_the_port(void *ctx)
{
	(void)ctx;
	return classic_grafport_current(bound_gp);
}

static void src_pattern(void *ctx, enum cfm_qd_pattern which, uint8_t out[CFM_QD_PATTERN_SIZE])
{
	(void)ctx;
	switch (which) {
	case CFM_QD_WHITE: GetQDGlobalsWhite(out); break;
	case CFM_QD_BLACK: GetQDGlobalsBlack(out); break;
	case CFM_QD_GRAY: GetQDGlobalsGray(out); break;
	case CFM_QD_LTGRAY: GetQDGlobalsLightGray(out); break;
	case CFM_QD_DKGRAY: GetQDGlobalsDarkGray(out); break;
	}
}

static void src_arrow(void *ctx, uint8_t out[CFM_QD_CURSOR_SIZE])
{
	(void)ctx;
	GetQDGlobalsArrow(out);
}

static void src_screen_bits(void *ctx, uint8_t out[CFM_QD_BITMAP_SIZE])
{
	(void)ctx;
	GetQDGlobalsScreenBits(out);
}

void classic_InitGraf(void *the_port_address)
{
	const struct cfm_qd_source src = { NULL, src_the_port, src_pattern, src_arrow, src_screen_bits };
	uint32_t at = (uint32_t)(uintptr_t)the_port_address;

	if (bound_gp == NULL || at < CFM_QD_BELOW_THEPORT) {
		fputs("classic: InitGraf ran with no launch bound, or its pointer is not above the QuickDraw globals\n", stderr);
		return;
	}
	/* a guest address is a host address, below 4 GiB */
	cfm_qd_init((uint8_t *)(uintptr_t)(at - CFM_QD_BELOW_THEPORT), &src);
	classic_put32((uint8_t *)(uintptr_t)bound_a5, at);
	classic_grafport_set_the_port_slot(bound_gp, (uint8_t *)(uintptr_t)at);
	classic_grafport_set_rand_seed_slot(bound_gp, (uint8_t *)(uintptr_t)(at - CFM_QD_BELOW_THEPORT));
}

void classic_InitFonts(void)
{
}

void classic_InitWindows(void)
{
}

void classic_InitMenus(void)
{
}
