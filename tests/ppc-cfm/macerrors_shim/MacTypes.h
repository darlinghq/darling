/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Stand-in for a host build of CarbonCore/MacErrors.h: its codes need nothing from this header, and the OSStatus helper it
   declares when DARLING is defined (as in the whole-tree build) needs only the type */
#include <stdint.h>
typedef int32_t OSStatus;
