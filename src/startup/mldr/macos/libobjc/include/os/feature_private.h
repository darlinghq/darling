/* SPDX-License-Identifier: GPL-3.0-only */
/* os_feature_enabled_simple as objc4 spells it, bare identifiers in a macro. libSystem exports the plain function; the macro
 * turns the two names into strings and calls it. */
#ifndef LS_OS_FEATURE_PRIVATE_H
#define LS_OS_FEATURE_PRIVATE_H
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
int os_feature_enabled_simple(const char *domain, const char *feature, bool default_value);
#ifdef __cplusplus
}
#endif
#define os_feature_enabled_simple(d, f, v) os_feature_enabled_simple(#d, #f, v)
#endif
