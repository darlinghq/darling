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

#ifndef _MLDR_MACHO_SWAP_H_
#define _MLDR_MACHO_SWAP_H_

#include <stdbool.h>
#include <stdint.h>
// the Mach-O definitions, or loader.h's own where the cctools headers are not there
#include "loader.h"

// A 32-bit Mach-O image of the other byte order (MH_CIGAM: a PowerPC image on a little-endian host), turned into
// this host's byte order so that the loader can read it: the header, and the load commands the loader reads. Of
// any other command, only cmd and cmdsize are converted. The mapped segments are left as they are: they are the
// guest's.

void mldr_macho_swap_header32(struct mach_header* header);

// Converts the `ncmds` commands in `cmds` (`sizeofcmds` bytes). Returns false, with the commands partly converted,
// when a command does not fit or is too short for its kind.
bool mldr_macho_swap_commands32(uint8_t* cmds, uint32_t ncmds, uint32_t sizeofcmds);

#endif // _MLDR_MACHO_SWAP_H_
