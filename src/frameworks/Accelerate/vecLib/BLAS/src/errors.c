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

/* What the BLAS does with a wrong argument, and the calls with which a program can change that (cblas.h) */

#include <BLAS/BLAS.h>

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "blas_errors.h"

static BLASParamErrorProc error_proc;

void SetBLASParamErrorProc(BLASParamErrorProc proc)
{
	error_proc = proc;
}

/*
 * A function set by the program is told the function and the position, and the call returns without doing anything.
 * Otherwise a message is printed and the program exits, as documented.
 *
 * QUIRK: the name of the parameter and its value are not passed on (an empty string and NULL), and the exit status
 * is -1. Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2).
 * Test: testWrongArguments() in tests/src/accelerate_blas_interface.c
 */
void blas_parameter_error(const char *function, int position)
{
	if (error_proc)
	{
		error_proc(function, "", &position, NULL);
		return;
	}
	fprintf(stderr, "** BLAS error: Parameter number %d passed to %s had an invalid value\n", position, function);
	exit(-1);
}

/*
 * Called by OpenBLAS with the padded name of a Fortran routine and the position in its argument list. The name and
 * position reported are always those of the C function, which has the matrix order in front except in level 1.
 *
 * QUIRK: that is so for a call of the Fortran routine too. Not documented. Evidence: black-box observation on
 * macOS 26.7.3 (tier 2). Test: testWrongArguments() in tests/src/accelerate_blas_interface.c
 *
 * OpenBLAS handles a row-major call as the column-major one with the operands exchanged, so that a wrong M is then
 * reported as N and the other way round. macOS gives the position in the call.
 */
__attribute__((visibility("hidden")))
int openblas_darling_argument_error(const char *routine, const int *position, int length)
{
	char function[32] = "cblas_";
	size_t end = strlen(function);

	for (int i = 0; i < length && routine[i] && routine[i] != ' ' && end < sizeof(function) - 1; i++)
		function[end++] = tolower((unsigned char) routine[i]);
	function[end] = 0;
	blas_parameter_error(function, *position + 1);
	return 0;
}

/* The error function of the reference C BLAS. Accelerate does not call it, as its header says. */
void cblas_xerbla(int position, const char *routine, const char *format, ...)
{
	va_list arguments;

	if (position)
		fprintf(stderr, "Parameter %d to routine %s was incorrect\n", position, routine);
	va_start(arguments, format);
	vfprintf(stderr, format, arguments);
	va_end(arguments);
	exit(-1);
}

/*
 * The error function of LAPACK, which passes the padded name of the routine. The prototype in fortran_blas.h has no
 * length argument, so that the name has to end by itself. LAPACK's routines set their INFO argument and return.
 */
int xerbla_(const char *routine, const int *position)
{
	int length = strcspn(routine, " ");
	fprintf(stderr, "** On entry to %-6.*s, parameter number %2d had an illegal value\n", length, routine, *position);
	return 0;
}

/* The same with a name that is an array of characters and its length */
int xerbla_array__(const char *routine, const int *length, const int *position)
{
	char name[33];
	int count = *length < 0 ? 0 : *length > 32 ? 32 : *length;

	memcpy(name, routine, count);
	name[count] = 0;
	return xerbla_(name, position);
}
