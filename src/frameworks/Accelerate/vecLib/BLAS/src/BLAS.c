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


#include <BLAS/BLAS.h>
#include <stdlib.h>
#include <stdio.h>

static int verbose = 0;

__attribute__((constructor))
static void initme(void) {
    verbose = getenv("STUB_VERBOSE") != NULL;
}

void* APL_dgemm(void)
{
    if (verbose) puts("STUB: APL_dgemm called");
    return NULL;
}

void* APL_dgemm_LU(void)
{
    if (verbose) puts("STUB: APL_dgemm_LU called");
    return NULL;
}

void* APL_dgemm_QR(void)
{
    if (verbose) puts("STUB: APL_dgemm_QR called");
    return NULL;
}

void* APL_dtrsm(void)
{
    if (verbose) puts("STUB: APL_dtrsm called");
    return NULL;
}

void* APL_sgemm(void)
{
    if (verbose) puts("STUB: APL_sgemm called");
    return NULL;
}

void* APL_sgemm_LU(void)
{
    if (verbose) puts("STUB: APL_sgemm_LU called");
    return NULL;
}

void* APL_sgemm_QR(void)
{
    if (verbose) puts("STUB: APL_sgemm_QR called");
    return NULL;
}

void* APL_strsm(void)
{
    if (verbose) puts("STUB: APL_strsm called");
    return NULL;
}

void* APPLE_NTHREADS(void)
{
    if (verbose) puts("STUB: APPLE_NTHREADS called");
    return NULL;
}

void* ATLU_DestroyThreadMemory(void)
{
    if (verbose) puts("STUB: ATLU_DestroyThreadMemory called");
    return NULL;
}

void* cblas_errprn(void)
{
    if (verbose) puts("STUB: cblas_errprn called");
    return NULL;
}

void* dgeCopy(void)
{
    if (verbose) puts("STUB: dgeCopy called");
    return NULL;
}

void* dgePack_A_NoTran(void)
{
    if (verbose) puts("STUB: dgePack_A_NoTran called");
    return NULL;
}

void* dgePack_A_Tran(void)
{
    if (verbose) puts("STUB: dgePack_A_Tran called");
    return NULL;
}

void* dgePack_B_NoTran(void)
{
    if (verbose) puts("STUB: dgePack_B_NoTran called");
    return NULL;
}

void* dgePack_B_Tran(void)
{
    if (verbose) puts("STUB: dgePack_B_Tran called");
    return NULL;
}

void* dgeSetZero(void)
{
    if (verbose) puts("STUB: dgeSetZero called");
    return NULL;
}

void* double_general_add(void)
{
    if (verbose) puts("STUB: double_general_add called");
    return NULL;
}

void* double_general_add_scalar(void)
{
    if (verbose) puts("STUB: double_general_add_scalar called");
    return NULL;
}

void* double_general_elementwise_product(void)
{
    if (verbose) puts("STUB: double_general_elementwise_product called");
    return NULL;
}

void* double_general_permute_cols(void)
{
    if (verbose) puts("STUB: double_general_permute_cols called");
    return NULL;
}

void* double_general_permute_rows(void)
{
    if (verbose) puts("STUB: double_general_permute_rows called");
    return NULL;
}

void* double_general_product_scalar(void)
{
    if (verbose) puts("STUB: double_general_product_scalar called");
    return NULL;
}

void* double_general_splat(void)
{
    if (verbose) puts("STUB: double_general_splat called");
    return NULL;
}

void* double_general_sub_scalar(void)
{
    if (verbose) puts("STUB: double_general_sub_scalar called");
    return NULL;
}

void* double_general_transpose(void)
{
    if (verbose) puts("STUB: double_general_transpose called");
    return NULL;
}

void* double_inner_product_scalar(void)
{
    if (verbose) puts("STUB: double_inner_product_scalar called");
    return NULL;
}

void* double_outer_product_scalar(void)
{
    if (verbose) puts("STUB: double_outer_product_scalar called");
    return NULL;
}

void* dtrCopyLower(void)
{
    if (verbose) puts("STUB: dtrCopyLower called");
    return NULL;
}

void* dtrSetZeroLower(void)
{
    if (verbose) puts("STUB: dtrSetZeroLower called");
    return NULL;
}

void* float_general_add(void)
{
    if (verbose) puts("STUB: float_general_add called");
    return NULL;
}

void* float_general_add_scalar(void)
{
    if (verbose) puts("STUB: float_general_add_scalar called");
    return NULL;
}

void* float_general_elementwise_product(void)
{
    if (verbose) puts("STUB: float_general_elementwise_product called");
    return NULL;
}

void* float_general_permute_cols(void)
{
    if (verbose) puts("STUB: float_general_permute_cols called");
    return NULL;
}

void* float_general_permute_rows(void)
{
    if (verbose) puts("STUB: float_general_permute_rows called");
    return NULL;
}

void* float_general_product_scalar(void)
{
    if (verbose) puts("STUB: float_general_product_scalar called");
    return NULL;
}

void* float_general_splat(void)
{
    if (verbose) puts("STUB: float_general_splat called");
    return NULL;
}

void* float_general_sub_scalar(void)
{
    if (verbose) puts("STUB: float_general_sub_scalar called");
    return NULL;
}

void* float_general_transpose(void)
{
    if (verbose) puts("STUB: float_general_transpose called");
    return NULL;
}

void* float_inner_product_scalar(void)
{
    if (verbose) puts("STUB: float_inner_product_scalar called");
    return NULL;
}

void* float_outer_product_scalar(void)
{
    if (verbose) puts("STUB: float_outer_product_scalar called");
    return NULL;
}

void* getHardwareInfo(void)
{
    if (verbose) puts("STUB: getHardwareInfo called");
    return NULL;
}

void* sgeCopy(void)
{
    if (verbose) puts("STUB: sgeCopy called");
    return NULL;
}

void* sgePack_A_NoTran(void)
{
    if (verbose) puts("STUB: sgePack_A_NoTran called");
    return NULL;
}

void* sgePack_A_Tran(void)
{
    if (verbose) puts("STUB: sgePack_A_Tran called");
    return NULL;
}

void* sgePack_B_NoTran(void)
{
    if (verbose) puts("STUB: sgePack_B_NoTran called");
    return NULL;
}

void* sgePack_B_Tran(void)
{
    if (verbose) puts("STUB: sgePack_B_Tran called");
    return NULL;
}

void* sgeSetZero(void)
{
    if (verbose) puts("STUB: sgeSetZero called");
    return NULL;
}

void* strCopyLower(void)
{
    if (verbose) puts("STUB: strCopyLower called");
    return NULL;
}

void* strSetZeroLower(void)
{
    if (verbose) puts("STUB: strSetZeroLower called");
    return NULL;
}
