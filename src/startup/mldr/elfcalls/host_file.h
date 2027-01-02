/*
This file is part of Darling.

Copyright (C) 2027 Lubos Dolezel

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

#ifndef _HOST_FILE_H_
#define _HOST_FILE_H_

#include "elfcalls.h"

// The host_file, host_file_close and guest_file entries of struct elf_calls (elfcalls.h)
void* __mldr_host_file(void* file, elf_file_transfer_t transfer, int kept, int descriptor);
void __mldr_host_file_close(void* host_file);
void* __mldr_guest_file(void* pointer);

#endif // _HOST_FILE_H_
