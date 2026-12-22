/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* classic_glue_import_data for the host tests that link classic_nav.c (through classic_cfm68k_load or classic_mm.c) and define classic_glue_import but
   not this: classic_nav_NavServicesCanRun asks whether Darling has a function, which the test's own classic_glue_import answers. It is linked into the
   test executables only, never into a library: a consumer that lacks the real resolver must fail to link. */
#include <stdint.h>

#include "classic_glue.h"

void *classic_glue_import_data(const char *name)
{
	return (void *)(uintptr_t)classic_glue_import(name);
}
