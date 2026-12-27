/* SPDX-License-Identifier: GPL-3.0-only */
/* The one os_variant call objc4 makes; libSystem exports it. */
#ifndef LS_OS_VARIANT_PRIVATE_H
#define LS_OS_VARIANT_PRIVATE_H
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
int os_variant_has_internal_diagnostics(const char *subsystem);
#ifdef __cplusplus
}
#endif
#endif
