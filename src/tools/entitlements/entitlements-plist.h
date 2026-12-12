/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef DARLING_TOOLS_ENTITLEMENTS_PLIST_H
#define DARLING_TOOLS_ENTITLEMENTS_PLIST_H

#include <CoreFoundation/CoreFoundation.h>

#include "entitlements-der.h"

enum ent_number_policy {
	ENT_NUMBERS_INTEGERS_ONLY,
	ENT_NUMBERS_DERQ,
	ENT_NUMBERS_CORE_ENTITLEMENTS,
};

/*
 * Builds the tree of @p plist (a dictionary of booleans, numbers, strings, arrays and dictionaries).
 * The caller selects the policy for converting real numbers.
 * Returns 0 on success; the tree is released with ent_value_free. On failure it returns -1, sets
 * *@p error to a static message (an unsupported value, a non-string key, an integer outside
 * the 64-bit range, out of memory) and leaves nothing to release.
 */
int ent_value_from_plist(CFPropertyListRef plist, enum ent_number_policy number_policy, struct ent_value* out, const char** error);

#endif
