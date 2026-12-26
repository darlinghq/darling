/* SPDX-License-Identifier: APSL-2.0 */
/* Portions Copyright (c) Darling contributors. Licensed under the Apple Public Source License Version 2.0 (https://www.opensource.apple.com/apsl/). */
/* No Darling server on macOS: the configuration is never available, so dyld allows everything. */
#pragma once
enum dserver_code_signing_policy { dserver_code_signing_policy_off, dserver_code_signing_policy_warn, dserver_code_signing_policy_enforce };
typedef struct { enum dserver_code_signing_policy code_signing_policy; int seal_images; } dserver_system_config_t;
static inline int __darling_get_system_config(dserver_system_config_t *config) { (void)config; return -1; }
