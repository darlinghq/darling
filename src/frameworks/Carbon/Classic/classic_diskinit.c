/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* See classic_diskinit.h. */
#include "classic_diskinit.h"

enum { NO_ERR = 0, NS_DRV_ERR = -56 };  /* nsDrvErr: no such drive (Inside Macintosh: Files, result codes) */

void classic_DILoad(void)
{
}

void classic_DIUnload(void)
{
}

int16_t classic_DIBadMount(uint32_t where, int32_t message)
{
	(void)where;
	(void)message;
	return NO_ERR;
}

int16_t classic_DIFormat(int16_t drive)
{
	(void)drive;
	return NS_DRV_ERR;
}

int16_t classic_DIVerify(int16_t drive)
{
	(void)drive;
	return NS_DRV_ERR;
}

int16_t classic_DIZero(int16_t drive, void *name)
{
	(void)drive;
	(void)name;
	return NS_DRV_ERR;
}
