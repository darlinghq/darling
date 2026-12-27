// SPDX-License-Identifier: GPL-3.0-only
// Compiled with the guest's private libc headers: the window headers must build there, and with a 32-bit layout (asserts in the headers).
#include "dh_window_shm.h"
#include "dh_window_proto.h"
int guest_hdr(dhw_region *r, const dhw_wait *w) { dhw_frame f; return dhw_take(r, 8, 8, &f) + dhw_lock_wait(r, DHW_LOCK_GUEST, w) + (int)DH_WINDOW_N_SCHEMA; }
