/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Compressed resources of a 68K application: CarbonCore's Resource Manager asks here to have a 'dcmp' resource's 68K code unpack one. */
#ifndef CLASSIC_DCMP_H
#define CLASSIC_DCMP_H

#include <stdint.h>

/* Gives the Resource Manager the decompressor, which runs on the engine while the program runs (classic_callable.h) */
void classic_dcmp_install(void);
/* The function CarbonCore asks when it loads a resource into its empty handle (_ResourceManagerSetLoader); NULL removes it */
void classic_resource_loader_install(void (*loader)(void *handle));
/* Makes size bytes at bytes the contents of the Carbon handle destination */
void classic_resource_set(void *destination, const void *bytes, int32_t size);
/* Gives the empty handle destination the bytes of the Carbon handle source */
void classic_resource_copy(void *destination, void *source);

#endif
