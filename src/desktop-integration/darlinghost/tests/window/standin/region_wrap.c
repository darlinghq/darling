// SPDX-License-Identifier: GPL-3.0-only
// TEST SHIM, not a copy: the tests build provider/dh_region.c with -Ddh_region_create=dh_region_create_real, so that this wrapper sits in
// front of the real function and a test can make the next create fail the way the kernel can. Nothing under provider/ uses this directory.
#include "dh_region.h"
int standin_region_fail; // a test sets it to make the next create fail
int32_t dh_region_create_real(dh_region *r, uint64_t bytes);
int32_t dh_region_create(dh_region *r, uint64_t bytes)
{
	if (__atomic_exchange_n(&standin_region_fail, 0, __ATOMIC_RELAXED)) { *r = (dh_region){ 0 }; return DH_E_PROVIDER; }
	return dh_region_create_real(r, bytes);
}
