/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#ifndef DARLING_APPLEARCHIVE_XAT_H
#define DARLING_APPLEARCHIVE_XAT_H

#include <AppleArchive/AppleArchive.h>

/* A negative descriptor validates the blob without applying it. */
__attribute__((visibility("hidden"))) int aa_apply_xat(int fd, const uint8_t *bytes, size_t size,
    AAFlagSet flags);

#endif
