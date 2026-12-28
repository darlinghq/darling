/* SPDX-License-Identifier: GPL-3.0-only */
/* In-launcher binder: applies an image's rebase and classic (non-lazy) bind opcodes against the
 * exports of already-mapped dylibs, without dyld. Raw syscalls only. */
#ifndef MACMLDR_BINDER_H
#define MACMLDR_BINDER_H

#include "macho_map.h"

/* Rebases `img` by its slide, binds its imports against `libs` (matched by install name, so the
 * order does not matter) and then re-protects segments flagged read-only. Libraries must already be
 * linked if they have imports of their own. Any problem is fatal: exit(1) with a message. */
void binder_link(const struct macho_image *img, const struct macho_image *const *libs, int nlibs);

/* Address (slid) of the external symbol `name` defined in `lib`, or 0. Fatal on a corrupt symbol table. */
uint64_t binder_lookup(const struct macho_image *lib, const char *name);

#endif
