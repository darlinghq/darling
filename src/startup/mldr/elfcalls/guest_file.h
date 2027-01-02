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

#ifndef _GUEST_FILE_H_
#define _GUEST_FILE_H_

// Guest code, for the generated wrappers of host libraries (src/libelfloader/wrapgen) that have functions with a FILE
// argument: the host's stdio cannot use the guest's FILE, so the function gets a host FILE that stands for it
// (host_file.c).

#include <stdio.h>
#include "elfcalls.h"

extern struct elf_calls* _elfcalls;

// Does what the host library does to the host FILE to the guest's.
static int guest_file_transfer(void* file, int operation, void* data, int size)
{
	FILE* const stream = (FILE*)file;
	size_t count;
	switch (operation) {
	case ELF_FILE_READ:
		count = fread(data, 1, (size_t)size, stream);
		return count == 0 && ferror(stream) ? -1 : (int)count;
	case ELF_FILE_WRITE:
		return (int)fwrite(data, 1, (size_t)size, stream);
	case ELF_FILE_WRITE_THROUGH:
		count = fwrite(data, 1, (size_t)size, stream);
		return fflush(stream) == 0 ? (int)count : 0;
	case ELF_FILE_SEEK_SET:
	case ELF_FILE_SEEK_CUR:
	case ELF_FILE_SEEK_END: {
		int64_t* const position = (int64_t*)data;
		const int whence = operation == ELF_FILE_SEEK_SET ? SEEK_SET : operation == ELF_FILE_SEEK_CUR ? SEEK_CUR : SEEK_END;
		if (fseeko(stream, *position, whence) != 0)
			return -1;
		*position = ftello(stream);
		return *position < 0 ? -1 : 0;
	}
	default:
		return -1;
	}
}

// The host FILE for a function that is done with it when it returns; guest_file_done() afterwards.
static __attribute__((unused)) void* guest_file_for_call(FILE* file)
{
	return file ? ELFCALL(_elfcalls, host_file)(file, ELFCALLS_STRIP(guest_file_transfer), 0, -1) : NULL;
}

// The host FILE for a function that keeps it. The library may flush it at any time, which the host's stdio tells nobody
// about, so whatever it writes goes through the guest's buffer at once.
static __attribute__((unused)) void* guest_file_for_keeping(FILE* file)
{
	return file ? ELFCALL(_elfcalls, host_file)(file, ELFCALLS_STRIP(guest_file_transfer), 1, -1) : NULL;
}

// The host FILE for a function that uses the FILE's descriptor and not its position, such as to map the file;
// guest_file_done() afterwards.
static __attribute__((unused)) void* guest_file_for_descriptor(FILE* file)
{
	return file ? ELFCALL(_elfcalls, host_file)(file, ELFCALLS_STRIP(guest_file_transfer), 0, fileno(file)) : NULL;
}

static __attribute__((unused)) void guest_file_done(void* host_file)
{
	if (host_file)
		ELFCALL(_elfcalls, host_file_close)(host_file);
}

// For a result that may be a FILE the library kept: the guest's FILE it stands for.
static __attribute__((unused)) void* guest_file_kept(void* pointer)
{
	return ELFCALL(_elfcalls, guest_file)(pointer);
}

#endif // _GUEST_FILE_H_
