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

// Host FILEs that stand for FILEs of the guest's C library, for host library functions that take one.
//
// Such a FILE has no buffer and no position of its own: every read, write and seek of the host library becomes one of the
// guest's FILE, made by guest code. So what the guest has buffered is neither lost nor overtaken, the position is right
// for both sides before, during and after the call, and a FILE without a descriptor (funopen(), open_memstream()) works.

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "host_file.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <unistd.h>

struct guest_stream {
	struct guest_stream* next;
	void* file;                     // the guest's
	elf_file_transfer_t transfer;
	int kept;
	FILE* host;
};

// The FILEs of functions that keep theirs. They are never closed, as nothing tells when the library is done with one, but
// each is used again when the guest hands over the same FILE. The guest's C library uses the memory of a closed FILE for
// the next one it opens, so there are at most as many as the guest had FILEs open at a time. Entries are only ever added,
// at the head: the list needs no lock, which a fork() could leave taken.
static _Atomic(struct guest_stream*) kept_streams;

static ssize_t stream_read(void* cookie, char* buffer, size_t size)
{
	const struct guest_stream* stream = cookie;
	const int count = stream->transfer(stream->file, ELF_FILE_READ, buffer, size > INT_MAX ? INT_MAX : (int)size);
	// A read after the end was seen does not get here, and the guest's rewind() or fseek() cannot tell a host FILE that
	// stays that the end is no longer where it was. So that one never sees the end, only a read that fails: the library
	// gets the same short count.
	return count == 0 && stream->kept ? -1 : count;
}

static ssize_t stream_write(void* cookie, const char* buffer, size_t size)
{
	const struct guest_stream* stream = cookie;
	const int operation = stream->kept ? ELF_FILE_WRITE_THROUGH : ELF_FILE_WRITE;
	size_t done = 0;
	while (done < size) {
		const int count = size - done > INT_MAX ? INT_MAX : (int)(size - done);
		const int written = stream->transfer(stream->file, operation, (void*)(buffer + done), count);
		if (written > 0)
			done += (size_t)written;
		if (written != count)
			break; // the host's stdio takes fewer bytes than it asked for as an error
	}
	return (ssize_t)done;
}

static int stream_seek(void* cookie, off64_t* offset, int whence)
{
	const struct guest_stream* stream = cookie;
	int64_t position = *offset;
	const int operation = whence == SEEK_SET ? ELF_FILE_SEEK_SET : whence == SEEK_CUR ? ELF_FILE_SEEK_CUR : ELF_FILE_SEEK_END;
	if (stream->transfer(stream->file, operation, &position, sizeof(position)) != 0)
		return -1;
	*offset = position;
	return 0;
}

#ifdef __BIONIC__
// Android's C library has the BSD function instead of fopencookie().
static int bionic_read(void* cookie, char* buffer, int size) { return (int)stream_read(cookie, buffer, (size_t)size); }
static int bionic_write(void* cookie, const char* buffer, int size) { return (int)stream_write(cookie, buffer, (size_t)size); }
static fpos64_t bionic_seek(void* cookie, fpos64_t offset, int whence)
{
	off64_t position = offset;
	return stream_seek(cookie, &position, whence) == 0 ? position : -1;
}
#endif

static int stream_close(void* cookie)
{
	free(cookie); // the guest's FILE stays open: it is the guest's to close
	return 0;
}

// For reading and writing: the guest's FILE knows which of them it can do, and fails the other.
static FILE* open_stream(struct guest_stream* stream)
{
#ifdef __BIONIC__
	return funopen64(stream, bionic_read, bionic_write, bionic_seek, stream_close);
#else
	return fopencookie(stream, "r+", (cookie_io_functions_t){ stream_read, stream_write, stream_seek, stream_close });
#endif
}

static FILE* open_descriptor(int descriptor)
{
	const int flags = fcntl(descriptor, F_GETFL);
	const int copy = flags < 0 ? -1 : fcntl(descriptor, F_DUPFD_CLOEXEC, 0);
	if (copy < 0)
		return NULL;
	const int access = flags & O_ACCMODE;
	FILE* host = fdopen(copy, access == O_RDONLY ? "r" : access == O_WRONLY ? "w" : "r+");
	if (!host)
		close(copy);
	return host;
}

void* __mldr_host_file(void* file, elf_file_transfer_t transfer, int kept, int descriptor)
{
	if (descriptor >= 0)
		return open_descriptor(descriptor);

	if (kept) {
		for (struct guest_stream* stream = atomic_load(&kept_streams); stream; stream = stream->next) {
			if (stream->file == file && stream->transfer == transfer) {
				clearerr(stream->host); // it may have stood for a FILE the guest has closed since
				return stream->host;
			}
		}
	}

	struct guest_stream* stream = malloc(sizeof(*stream));
	if (!stream)
		return NULL;
	*stream = (struct guest_stream){ .file = file, .transfer = transfer, .kept = kept };
	stream->host = open_stream(stream);
	if (!stream->host) {
		free(stream);
		return NULL;
	}
	setvbuf(stream->host, NULL, _IONBF, 0);
	if (kept) {
		stream->next = atomic_load(&kept_streams);
		while (!atomic_compare_exchange_weak(&kept_streams, &stream->next, stream))
			;
	}
	return stream->host;
}

void __mldr_host_file_close(void* host_file)
{
	fclose(host_file);
}

void* __mldr_guest_file(void* pointer)
{
	for (struct guest_stream* stream = atomic_load(&kept_streams); stream; stream = stream->next)
		if (stream->host == pointer)
			return stream->file;
	return pointer;
}
