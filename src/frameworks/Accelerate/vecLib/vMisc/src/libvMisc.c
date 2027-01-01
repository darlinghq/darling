/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/


#include <libvMisc/libvMisc.h>
#include <stdlib.h>
#include <stdio.h>

static int verbose = 0;

__attribute__((constructor))
static void initme(void) {
    verbose = getenv("STUB_VERBOSE") != NULL;
}

/*
void* VVEXPF(void)
{
    if (verbose) puts("STUB: VVEXPF called");
    return NULL;
}
*/

/*
void* VVEXPF_(void)
{
    if (verbose) puts("STUB: VVEXPF_ called");
    return NULL;
}
*/

/*
void* VVLOG10F(void)
{
    if (verbose) puts("STUB: VVLOG10F called");
    return NULL;
}
*/

/*
void* VVLOG10F_(void)
{
    if (verbose) puts("STUB: VVLOG10F_ called");
    return NULL;
}
*/

/*
void* VVLOG2F(void)
{
    if (verbose) puts("STUB: VVLOG2F called");
    return NULL;
}
*/

/*
void* VVLOG2F_(void)
{
    if (verbose) puts("STUB: VVLOG2F_ called");
    return NULL;
}
*/

/*
void* VVTANHF(void)
{
    if (verbose) puts("STUB: VVTANHF called");
    return NULL;
}
*/

/*
void* VVTANHF_(void)
{
    if (verbose) puts("STUB: VVTANHF_ called");
    return NULL;
}
*/

void* __cblas_isamax(void)
{
    if (verbose) puts("STUB: __cblas_isamax called");
    return NULL;
}

void* __cblas_sasum(void)
{
    if (verbose) puts("STUB: __cblas_sasum called");
    return NULL;
}

void* __cblas_saxpy(void)
{
    if (verbose) puts("STUB: __cblas_saxpy called");
    return NULL;
}

void* __cblas_sgemm(void)
{
    if (verbose) puts("STUB: __cblas_sgemm called");
    return NULL;
}

void* __cblas_sgemv(void)
{
    if (verbose) puts("STUB: __cblas_sgemv called");
    return NULL;
}

void* __cblas_srot(void)
{
    if (verbose) puts("STUB: __cblas_srot called");
    return NULL;
}

void* __cblas_sscal(void)
{
    if (verbose) puts("STUB: __cblas_sscal called");
    return NULL;
}

void* __cblas_sswap(void)
{
    if (verbose) puts("STUB: __cblas_sswap called");
    return NULL;
}

void* dMultMatMat_16x16(void)
{
    if (verbose) puts("STUB: dMultMatMat_16x16 called");
    return NULL;
}

void* dMultMatMat_32x32(void)
{
    if (verbose) puts("STUB: dMultMatMat_32x32 called");
    return NULL;
}

void* dMultMatMat_4x4(void)
{
    if (verbose) puts("STUB: dMultMatMat_4x4 called");
    return NULL;
}

void* dMultMatMat_8x8(void)
{
    if (verbose) puts("STUB: dMultMatMat_8x8 called");
    return NULL;
}

void* dMultMatVec_16x16(void)
{
    if (verbose) puts("STUB: dMultMatVec_16x16 called");
    return NULL;
}

void* dMultMatVec_32x32(void)
{
    if (verbose) puts("STUB: dMultMatVec_32x32 called");
    return NULL;
}

void* dMultMatVec_4x4(void)
{
    if (verbose) puts("STUB: dMultMatVec_4x4 called");
    return NULL;
}

void* dMultMatVec_8x8(void)
{
    if (verbose) puts("STUB: dMultMatVec_8x8 called");
    return NULL;
}

void* dMultVecMat_16x16(void)
{
    if (verbose) puts("STUB: dMultVecMat_16x16 called");
    return NULL;
}

void* dMultVecMat_32x32(void)
{
    if (verbose) puts("STUB: dMultVecMat_32x32 called");
    return NULL;
}

void* dMultVecMat_4x4(void)
{
    if (verbose) puts("STUB: dMultVecMat_4x4 called");
    return NULL;
}

void* dMultVecMat_8x8(void)
{
    if (verbose) puts("STUB: dMultVecMat_8x8 called");
    return NULL;
}

void* sMultMatMat_16x16(void)
{
    if (verbose) puts("STUB: sMultMatMat_16x16 called");
    return NULL;
}

void* sMultMatMat_32x32(void)
{
    if (verbose) puts("STUB: sMultMatMat_32x32 called");
    return NULL;
}

void* sMultMatMat_4x4(void)
{
    if (verbose) puts("STUB: sMultMatMat_4x4 called");
    return NULL;
}

void* sMultMatMat_8x8(void)
{
    if (verbose) puts("STUB: sMultMatMat_8x8 called");
    return NULL;
}

void* sMultMatVec_16x16(void)
{
    if (verbose) puts("STUB: sMultMatVec_16x16 called");
    return NULL;
}

void* sMultMatVec_32x32(void)
{
    if (verbose) puts("STUB: sMultMatVec_32x32 called");
    return NULL;
}

void* sMultMatVec_4x4(void)
{
    if (verbose) puts("STUB: sMultMatVec_4x4 called");
    return NULL;
}

void* sMultMatVec_8x8(void)
{
    if (verbose) puts("STUB: sMultMatVec_8x8 called");
    return NULL;
}

void* sMultVecMat_16x16(void)
{
    if (verbose) puts("STUB: sMultVecMat_16x16 called");
    return NULL;
}

void* sMultVecMat_32x32(void)
{
    if (verbose) puts("STUB: sMultVecMat_32x32 called");
    return NULL;
}

void* sMultVecMat_4x4(void)
{
    if (verbose) puts("STUB: sMultVecMat_4x4 called");
    return NULL;
}

void* sMultVecMat_8x8(void)
{
    if (verbose) puts("STUB: sMultVecMat_8x8 called");
    return NULL;
}

void* vMultMatMat_16x16(void)
{
    if (verbose) puts("STUB: vMultMatMat_16x16 called");
    return NULL;
}

void* vMultMatMat_32x32(void)
{
    if (verbose) puts("STUB: vMultMatMat_32x32 called");
    return NULL;
}

void* vMultMatMat_4x4(void)
{
    if (verbose) puts("STUB: vMultMatMat_4x4 called");
    return NULL;
}

void* vMultMatMat_8x8(void)
{
    if (verbose) puts("STUB: vMultMatMat_8x8 called");
    return NULL;
}

void* vMultMatVec_16x16(void)
{
    if (verbose) puts("STUB: vMultMatVec_16x16 called");
    return NULL;
}

void* vMultMatVec_32x32(void)
{
    if (verbose) puts("STUB: vMultMatVec_32x32 called");
    return NULL;
}

void* vMultMatVec_4x4(void)
{
    if (verbose) puts("STUB: vMultMatVec_4x4 called");
    return NULL;
}

void* vMultMatVec_8x8(void)
{
    if (verbose) puts("STUB: vMultMatVec_8x8 called");
    return NULL;
}

void* vMultVecMat_16x16(void)
{
    if (verbose) puts("STUB: vMultVecMat_16x16 called");
    return NULL;
}

void* vMultVecMat_32x32(void)
{
    if (verbose) puts("STUB: vMultVecMat_32x32 called");
    return NULL;
}

void* vMultVecMat_4x4(void)
{
    if (verbose) puts("STUB: vMultVecMat_4x4 called");
    return NULL;
}

void* vMultVecMat_8x8(void)
{
    if (verbose) puts("STUB: vMultVecMat_8x8 called");
    return NULL;
}

void* vec_sdot(void)
{
    if (verbose) puts("STUB: vec_sdot called");
    return NULL;
}

/*
void* vvexpf(void)
{
    if (verbose) puts("STUB: vvexpf called");
    return NULL;
}
*/

/*
void* vvexpf_(void)
{
    if (verbose) puts("STUB: vvexpf_ called");
    return NULL;
}
*/

/*
void* vvlog10f(void)
{
    if (verbose) puts("STUB: vvlog10f called");
    return NULL;
}
*/

/*
void* vvlog10f_(void)
{
    if (verbose) puts("STUB: vvlog10f_ called");
    return NULL;
}
*/

/*
void* vvlog2f(void)
{
    if (verbose) puts("STUB: vvlog2f called");
    return NULL;
}
*/

/*
void* vvlog2f_(void)
{
    if (verbose) puts("STUB: vvlog2f_ called");
    return NULL;
}
*/

/*
void* vvtanhf(void)
{
    if (verbose) puts("STUB: vvtanhf called");
    return NULL;
}
*/

/*
void* vvtanhf_(void)
{
    if (verbose) puts("STUB: vvtanhf_ called");
    return NULL;
}
*/
