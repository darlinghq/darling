/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Lubos Dolezel */
/* See MacRecordHeap.h. */
#include <CarbonCore/MacRecordHeap.h>
#include <CarbonCore/MacErrors.h>

#include <pthread.h>
#include <stdlib.h>
#include <string.h>

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static struct MemoryRecordHeap g_heap;
static int g_installed;

void _MemorySetRecordHeap(const struct MemoryRecordHeap* heap)
{
	pthread_mutex_lock(&g_lock);
	if (heap)
	{
		g_heap = *heap;
		g_installed = 1;
	}
	else
	{
		memset(&g_heap, 0, sizeof(g_heap));
		g_installed = 0;
	}
	pthread_mutex_unlock(&g_lock);
}

static struct MemoryRecordHeap current(int* installed)
{
	struct MemoryRecordHeap heap;

	pthread_mutex_lock(&g_lock);
	heap = g_heap;
	*installed = g_installed;
	pthread_mutex_unlock(&g_lock);
	return heap;
}

void* _RecordNewPtr(size_t size)
{
	int installed;
	struct MemoryRecordHeap heap = current(&installed);

	if (installed && heap.newPtr)
		return heap.newPtr(heap.ctx, (long) size);
	return calloc(1, size ? size : 1);
}

int _RecordPtrInCurrentHeap(const void* p)
{
	int installed;
	struct MemoryRecordHeap heap = current(&installed);

	return !installed || !heap.newPtr || (p && heap.ownsPtr(heap.ctx, p));
}

void _RecordDisposePtr(void* p)
{
	int installed;
	struct MemoryRecordHeap heap;

	if (!p)
		return;
	heap = current(&installed);
	if (installed && heap.ownsPtr(heap.ctx, p))
		heap.disposePtr(heap.ctx, p);
	else
		free(p);
}

void** _RecordNewHandle(size_t size)
{
	int installed;
	struct MemoryRecordHeap heap = current(&installed);

	if (installed && heap.newHandle)
		return heap.newHandle(heap.ctx, (long) size);

	void** h = malloc(sizeof(*h));

	if (!h)
		return NULL;
	*h = calloc(1, size ? size : 1);
	if (!*h)
	{
		free(h);
		return NULL;
	}
	return h;
}

int _RecordSetHandleSize(void** h, size_t size)
{
	int installed;
	struct MemoryRecordHeap heap = current(&installed);

	if (installed && heap.ownsHandle(heap.ctx, h))
		return heap.setHandleSize(heap.ctx, h, (long) size) != 0;
	/* a block made by malloc: the new bytes are not cleared, the callers set what they use */
	void* block = realloc(*h, size ? size : 1);

	if (!block)
		return 1;
	*h = block;
	return 0;
}

void _RecordDisposeHandle(void** h)
{
	int installed;
	struct MemoryRecordHeap heap;

	if (!h)
		return;
	heap = current(&installed);
	if (installed && heap.ownsHandle(heap.ctx, h))
		heap.disposeHandle(heap.ctx, h);
	else
	{
		free(*h);
		free(h);
	}
}

Handle _RecordNewMMHandle(size_t size)
{
	int installed;
	struct MemoryRecordHeap heap = current(&installed);

	if (installed && heap.newHandle)
		return (Handle) heap.newHandle(heap.ctx, (long) size);
	return NewHandleClear((long) size);
}

int _RecordSetMMHandleSize(Handle h, size_t size)
{
	int installed;
	struct MemoryRecordHeap heap = current(&installed);

	if (installed && heap.ownsHandle(heap.ctx, (void**) h))
		return heap.setHandleSize(heap.ctx, (void**) h, (long) size) != 0;
	SetHandleSize(h, (long) size);
	return MemError() != noErr;
}

long _RecordGetMMHandleSize(Handle h)
{
	int installed;
	struct MemoryRecordHeap heap = current(&installed);

	if (installed && h && heap.ownsHandle(heap.ctx, (void**) h))
		return heap.handleSize(heap.ctx, (void**) h);
	return GetHandleSize(h);
}

void _RecordDisposeMMHandle(Handle h)
{
	int installed;
	struct MemoryRecordHeap heap;

	if (!h)
		return;
	heap = current(&installed);
	if (installed && heap.ownsHandle(heap.ctx, (void**) h))
		heap.disposeHandle(heap.ctx, (void**) h);
	else
		DisposeHandle(h);
}

int _RecordHeapDisposeHandle(Handle h)
{
	int installed;
	struct MemoryRecordHeap heap = current(&installed);

	if (!installed || !h || !heap.ownsHandle(heap.ctx, (void**) h))
		return 0;
	heap.disposeHandle(heap.ctx, (void**) h);
	return 1;
}

int _RecordHeapHandleSize(Handle h, long* size)
{
	int installed;
	struct MemoryRecordHeap heap = current(&installed);

	if (!installed || !h || !heap.ownsHandle(heap.ctx, (void**) h))
		return 0;
	*size = heap.handleSize(heap.ctx, (void**) h);
	return 1;
}

int _RecordHeapSetHandleSize(Handle h, long size, long* err)
{
	int installed;
	struct MemoryRecordHeap heap = current(&installed);

	if (!installed || !h || !heap.ownsHandle(heap.ctx, (void**) h))
		return 0;
	*err = heap.setHandleSize(heap.ctx, (void**) h, size);
	return 1;
}

extern int _MemoryHandleKnown(Handle h);

long _RecordHandleBlockSize(void** h)
{
	int installed;
	struct MemoryRecordHeap heap = current(&installed);

	if (!h)
		return -1;
	if (!installed || (!heap.newHandle && !heap.ownsHandle(heap.ctx, h)))
		return _MemoryHandleKnown((Handle) h) ? GetHandleSize((Handle) h) : -1;
	return _RecordGetMMHandleSize((Handle) h);
}
