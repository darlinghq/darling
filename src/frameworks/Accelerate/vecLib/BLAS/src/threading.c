/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

/* Whether the calling thread's operations may use other threads (thread_api.h) */

#include <BLAS/BLAS.h>

/* darling/src/threads.c in OpenBLAS */
extern void openblas_darling_set_single_threaded(int single);
extern int openblas_darling_is_single_threaded(void);

int BLASSetThreading(const BLAS_THREADING threading)
{
	if (threading != BLAS_THREADING_MULTI_THREADED && threading != BLAS_THREADING_SINGLE_THREADED)
		return -1;
	openblas_darling_set_single_threaded(threading == BLAS_THREADING_SINGLE_THREADED);
	return 0;
}

BLAS_THREADING BLASGetThreading(void)
{
	return openblas_darling_is_single_threaded() ? BLAS_THREADING_SINGLE_THREADED : BLAS_THREADING_MULTI_THREADED;
}
