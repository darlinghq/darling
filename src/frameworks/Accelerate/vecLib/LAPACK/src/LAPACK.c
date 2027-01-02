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


#include <LAPACK/LAPACK.h>
#include <stdlib.h>
#include <stdio.h>

static int verbose = 0;

__attribute__((constructor))
static void initme(void) {
    verbose = getenv("STUB_VERBOSE") != NULL;
}

void* DLASD9(void)
{
    if (verbose) puts("STUB: DLASD9 called");
    return NULL;
}

void* DLASD9_(void)
{
    if (verbose) puts("STUB: DLASD9_ called");
    return NULL;
}

void* SLASD9(void)
{
    if (verbose) puts("STUB: SLASD9 called");
    return NULL;
}

void* SLASD9_(void)
{
    if (verbose) puts("STUB: SLASD9_ called");
    return NULL;
}

void* SMAXLOC(void)
{
    if (verbose) puts("STUB: SMAXLOC called");
    return NULL;
}

void* SMAXLOC_(void)
{
    if (verbose) puts("STUB: SMAXLOC_ called");
    return NULL;
}

void* dlasd9(void)
{
    if (verbose) puts("STUB: dlasd9 called");
    return NULL;
}

void* dlasd9_(void)
{
    if (verbose) puts("STUB: dlasd9_ called");
    return NULL;
}

void* slasd9(void)
{
    if (verbose) puts("STUB: slasd9 called");
    return NULL;
}

void* slasd9_(void)
{
    if (verbose) puts("STUB: slasd9_ called");
    return NULL;
}

void* smaxloc(void)
{
    if (verbose) puts("STUB: smaxloc called");
    return NULL;
}

void* smaxloc_(void)
{
    if (verbose) puts("STUB: smaxloc_ called");
    return NULL;
}
