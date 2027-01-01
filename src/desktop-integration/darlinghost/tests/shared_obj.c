// SPDX-License-Identifier: GPL-3.0-only
// The three functions of dh_shared.h as real functions, for tests/shared.sh to read their object code.
#include "dh_shared.h"
void obj_out(void *p, const void *s, size_t n) { dh_shared_out(p, s, n); }
void obj_in(void *s, const void *p, size_t n) { dh_shared_in(s, p, n); }
void obj_zero(void *s, size_t n) { dh_shared_zero(s, n); }
