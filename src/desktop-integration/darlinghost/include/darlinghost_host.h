// SPDX-License-Identifier: GPL-3.0-only
// darlinghost_host.h: host-only API of the DH_HOST_SIDE build of libdarlinghost (linked into fex_host/ppcg_host). Not part of
// darlinghost.h, not in the bridge's guest descriptions, never callable from guest code.
#ifndef DARLINGHOST_HOST_H
#define DARLINGHOST_HOST_H
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Resolves the provider once, on the emulator's main thread before the guest starts, and caches the send right. A raw bootstrap
// lookup (request 0x400000cf, private reply right) of $DH_PROVIDER_SERVICE when DH_PROVIDER_MODE=test, else org.darlinghq.host.
// DH_OK; DH_E_PROVIDER if the name is not found or DH_PROVIDER_PIDVERSION is missing or not a decimal uint32; DH_E_INVAL if
// called a second time in the same process. After a fork the child has none of the parent's rights and the library forgot the cached one: the emulator's fork path calls
// dh_host_resolve again in the child (with the child's own bootstrap port) before the child connects. In this build dh_connect never looks anything up and gives DH_E_PROVIDER without a successful resolve.
int32_t dh_host_resolve(void);

#ifdef __cplusplus
}
#endif
#endif
