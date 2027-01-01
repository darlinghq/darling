// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_machine.h"

#include <stdlib.h>

bool iigs_memory_init(struct iigs_memory *memory)
{
	*memory = (struct iigs_memory){0};
	memory->ram = calloc(IIGS_PAGE_COUNT, 256);
	return memory->ram != NULL;
}

void iigs_memory_free(struct iigs_memory *memory)
{
	free(memory->ram);
	memory->ram = NULL;
}
