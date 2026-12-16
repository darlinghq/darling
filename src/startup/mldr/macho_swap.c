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

#include "macho_swap.h"
#include <stddef.h>
#include <string.h>

static void swap_words(void* p, size_t count)
{
	uint32_t* words = p;
	for (size_t i = 0; i < count; i++)
		words[i] = __builtin_bswap32(words[i]);
}

static void swap_u64(uint64_t* value)
{
	*value = __builtin_bswap64(*value);
}

void mldr_macho_swap_header32(struct mach_header* header)
{
	swap_words(header, sizeof(*header) / sizeof(uint32_t));
}

// segment_command and its sections: everything but the names
static bool swap_segment(uint8_t* cmd, uint32_t cmdsize)
{
	if (cmdsize < sizeof(struct segment_command))
		return false;
	struct segment_command* seg = (struct segment_command*)cmd;
	swap_words(&seg->vmaddr, (sizeof(*seg) - offsetof(struct segment_command, vmaddr)) / sizeof(uint32_t));
	if (seg->nsects > (cmdsize - sizeof(*seg)) / sizeof(struct section))
		return false;
	struct section* sect = (struct section*)(seg + 1);
	for (uint32_t i = 0; i < seg->nsects; i++)
		swap_words(&sect[i].addr, (sizeof(sect[i]) - offsetof(struct section, addr)) / sizeof(uint32_t));
	return true;
}

bool mldr_macho_swap_commands32(uint8_t* cmds, uint32_t ncmds, uint32_t sizeofcmds)
{
	uint32_t p = 0;
	for (uint32_t i = 0; i < ncmds; i++)
	{
		if (sizeofcmds - p < sizeof(struct load_command))
			return false;
		struct load_command* lc = (struct load_command*)&cmds[p];
		swap_words(lc, 2);
		const uint32_t cmdsize = lc->cmdsize;
		if (cmdsize < sizeof(*lc) || (cmdsize & 3) != 0 || cmdsize > sizeofcmds - p)
			return false;
		uint8_t* cmd = &cmds[p];

		switch (lc->cmd)
		{
			case LC_SEGMENT:
				if (!swap_segment(cmd, cmdsize))
					return false;
				break;
			case LC_THREAD:
			case LC_UNIXTHREAD:
				// flavor, count and the state, all words, for as many states as there are
				swap_words(cmd + sizeof(*lc), (cmdsize - sizeof(*lc)) / sizeof(uint32_t));
				break;
			case LC_LOAD_DYLINKER:
			case LC_ID_DYLINKER:
			case LC_DYLD_ENVIRONMENT:
				if (cmdsize < sizeof(struct dylinker_command))
					return false;
				swap_words(&((struct dylinker_command*)cmd)->name.offset, 1);
				break;
			case LC_MAIN:
				if (cmdsize < sizeof(struct entry_point_command))
					return false;
				swap_u64(&((struct entry_point_command*)cmd)->entryoff);
				swap_u64(&((struct entry_point_command*)cmd)->stacksize);
				break;
			case LC_BUILD_VERSION:
				if (cmdsize < sizeof(struct build_version_command))
					return false;
				swap_words(&((struct build_version_command*)cmd)->platform, 1);
				break;
			case LC_CODE_SIGNATURE:
			case LC_SEGMENT_SPLIT_INFO:
			case LC_FUNCTION_STARTS:
			case LC_DATA_IN_CODE:
			case LC_DYLIB_CODE_SIGN_DRS:
				if (cmdsize < sizeof(struct linkedit_data_command))
					return false;
				swap_words(&((struct linkedit_data_command*)cmd)->dataoff, 2);
				break;
			default:
				// LC_UUID is bytes; the loader reads nothing else
				break;
		}
		p += cmdsize;
	}
	return true;
}
