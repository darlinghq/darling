/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Compressed resources of a 68K application: CarbonCore's Resource Manager asks here to have a 'dcmp' resource's 68K code unpack one. */
#ifndef CLASSIC_DCMP_H
#define CLASSIC_DCMP_H

/* Gives the Resource Manager the decompressor, which runs on the engine while the program runs (classic_callable.h) */
void classic_dcmp_install(void);

#endif
