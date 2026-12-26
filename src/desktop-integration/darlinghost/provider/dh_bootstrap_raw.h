// SPDX-License-Identifier: GPL-3.0-only
// Raw bootstrap check_in and look_up against machsrv. The host libSystem's bootstrap_check_in/bootstrap_look_up get kr 22 from
// machsrv (known-issues.md), so the request is built byte by byte. Host code (provider, and later the bridge's host side).
#ifndef DH_BOOTSTRAP_RAW_H
#define DH_BOOTSTRAP_RAW_H
#include <mach/mach.h>
#include <stdint.h>

// 0 with *port set (check_in: the receive right; look_up: a send right), a positive machsrv error code, or -(kern_return_t).
int32_t dh_bs_check_in(mach_port_t bootstrap, const char *name, mach_port_t *port);
int32_t dh_bs_look_up(mach_port_t bootstrap, const char *name, mach_port_t *port);
#endif
