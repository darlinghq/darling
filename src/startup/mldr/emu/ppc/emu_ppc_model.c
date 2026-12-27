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

#include "emu_ppc.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The vector instructions have a JIT on x86-64 hosts only
#ifdef __x86_64__
#define DEFAULT_MODEL EMU_PPC_MODEL_G4
#else
#define DEFAULT_MODEL EMU_PPC_MODEL_G3
#endif

static enum emu_ppc_model selected;

static void select_model(void)
{
	const char* const value = getenv("DARLING_PPC_CPU");

	selected = DEFAULT_MODEL;
	if (value == NULL)
		return;
	if (strcmp(value, "G3") == 0)
		selected = EMU_PPC_MODEL_G3;
	else if (strcmp(value, "G4") == 0)
		selected = EMU_PPC_MODEL_G4;
	else
		fprintf(stderr, "mldr: DARLING_PPC_CPU=\"%s\" is not G3 or G4\n", value);
}

enum emu_ppc_model emu_ppc_model(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, select_model);
	return selected;
}
