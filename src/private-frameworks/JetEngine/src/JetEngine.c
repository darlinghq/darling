/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include <stddef.h>

/* Without Swift this is a load-only image: it satisfies LC_LOAD_DYLIB when callers bind no symbols from JetEngine.
   Any strong bind to a symbol this image does not export fails loudly in dyld. */
