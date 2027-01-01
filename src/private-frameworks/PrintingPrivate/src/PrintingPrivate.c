/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#include <PrintingPrivate/PrintingPrivate.h>
#include <stdio.h>
#include <stdlib.h>

static int verbose = 0;

__attribute__((constructor))
static void PrintingPrivate_stub_loaded(void)
{
	verbose = getenv("STUB_VERBOSE") != NULL;
}

// Observed on macOS 26 (in6-probe9-20261226, p-print-ls): call(NULL) returns 0.
void *PMCreatePKPrinterInfoControllerPrivate(void *printer)
{
	(void)printer;
	if (verbose)
		fprintf(stderr, "STUB: PMCreatePKPrinterInfoControllerPrivate called\n");
	return NULL;
}

// Observed on macOS 26 (in6-probe9-20261226, p-print-ls): call(NULL) returns 0.
void *PMCreatePrinterInfoControllerPrivate(void *printer)
{
	(void)printer;
	if (verbose)
		fprintf(stderr, "STUB: PMCreatePrinterInfoControllerPrivate called\n");
	return NULL;
}

// Observed on macOS 26 (in6-probe9-20261226, p-print-ls): call(NULL) returns 0.
int32_t PMRemovePMPrinter(void *printer)
{
	(void)printer;
	if (verbose)
		fprintf(stderr, "STUB: PMRemovePMPrinter called\n");
	return 0;
}
