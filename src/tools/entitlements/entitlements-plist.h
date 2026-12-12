/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef DARLING_TOOLS_ENTITLEMENTS_PLIST_H
#define DARLING_TOOLS_ENTITLEMENTS_PLIST_H

#include <CoreFoundation/CoreFoundation.h>

#include "entitlements-der.h"

/*
 * Builds the tree of @p plist (a dictionary of booleans, numbers, strings, arrays and dictionaries).
 * With convert_reals, real numbers are coerced to signed 64-bit integers as in derq.
 * Returns 0 on success; the tree is released with ent_value_free. On failure it returns -1, sets
 * *@p error to a static message (an unsupported value, a non-string key, an integer outside
 * the 64-bit range, out of memory) and leaves nothing to release.
 */
int ent_value_from_plist(CFPropertyListRef plist, bool convert_reals, struct ent_value* out, const char** error);

void ent_value_free(struct ent_value* value);

#endif
