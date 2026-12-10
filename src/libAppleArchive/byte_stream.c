/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include "byte_stream.h"
#include <errno.h>

static bool byte_stream_cancelled(AAByteStream stream)
{
	// QUIRK: On macOS 26.7.3, a file stream read after cancellation returns -1
	// without changing errno. Covered by tests/applearchive-file-streams.c.
	return __atomic_load_n(&stream->cancelled, __ATOMIC_RELAXED);
}

ssize_t AAByteStreamRead(AAByteStream stream, void *buffer, size_t count)
{
	if (byte_stream_cancelled(stream))
		return -1;
	return stream->ops->read(stream, buffer, count);
}

ssize_t AAByteStreamPRead(AAByteStream stream, void *buffer, size_t count, off_t offset)
{
	if (byte_stream_cancelled(stream))
		return -1;
	if (stream->ops->pread)
		return stream->ops->pread(stream, buffer, count, offset);
	errno = ESPIPE;
	return -1;
}

ssize_t AAByteStreamWrite(AAByteStream stream, const void *buffer, size_t count)
{
	if (byte_stream_cancelled(stream))
		return -1;
	if (stream->ops->write)
		return stream->ops->write(stream, buffer, count);
	errno = EBADF;
	return -1;
}

ssize_t AAByteStreamPWrite(AAByteStream stream, const void *buffer, size_t count, off_t offset)
{
	if (byte_stream_cancelled(stream))
		return -1;
	if (stream->ops->pwrite)
		return stream->ops->pwrite(stream, buffer, count, offset);
	errno = EBADF;
	return -1;
}

off_t AAByteStreamSeek(AAByteStream stream, off_t offset, int whence)
{
	if (byte_stream_cancelled(stream))
		return -1;
	if (stream->ops->seek)
		return stream->ops->seek(stream, offset, whence);
	errno = ESPIPE;
	return -1;
}

void AAByteStreamCancel(AAByteStream stream)
{
	__atomic_store_n(&stream->cancelled, true, __ATOMIC_RELAXED);
}

int AAByteStreamClose(AAByteStream stream)
{
	return stream ? stream->ops->close(stream) : 0;
}
