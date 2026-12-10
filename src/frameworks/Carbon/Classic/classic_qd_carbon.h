/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The classic layer's QuickDraw seam over Darling's QuickDraw (classic_qd_carbon.c), for the launcher. */
#ifndef CLASSIC_QD_CARBON_H
#define CLASSIC_QD_CARBON_H

#include "classic_grafport.h"

const struct classic_qd_host *classic_qd_carbon_host(void);

/* the traps PackBits and UnpackBits of an application with 24-bit addressing (trap-status.tsv fn24=) */
void classic24_PackBits(void *srcp, void *dstp, int16_t count);
void classic24_UnpackBits(void *srcp, void *dstp, int16_t count);

#endif
