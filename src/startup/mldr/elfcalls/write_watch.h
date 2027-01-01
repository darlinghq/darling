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

#ifndef _MLDR_WRITE_WATCH_H_
#define _MLDR_WRITE_WATCH_H_

#include <stddef.h>

// The memory_written entry of struct elf_calls (elfcalls.h)
int __mldr_memory_written(const void* address, size_t length);

// (mldr.c) moves a descriptor mldr keeps for itself out of the way of the guest's, with close-on-exec set; -1 if it
// cannot, and the descriptor is closed then
int __mldr_hide_fd(int fd);

#endif
