/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Lubos Dolezel */
/* The heap of the records that a program's own code reads and writes through pointers: the Toolbox's windows and ports,
   the pixels of a port, the handles of regions, pictures, TextEdit records and their text, the records of controls and the text
   of dialog items. These are Darling's own records, which a program of a classic Mac OS application dereferences (a WindowPtr is a pointer to the window's record, a region handle's block starts with the
   region's size and bounding box). Darling's frameworks allocate them through these routines instead of malloc, so that a
   program that can address only part of memory (24-bit addressing: the first 16 MiB) gets them where it can reach them.

   By default the routines are malloc and free. An application layer that needs the records elsewhere installs a heap with
   _MemorySetRecordHeap before the program runs; a record made earlier is released the way it was made. Not an Apple API:
   a private interface between Darling's frameworks (like _QDPortInitInStorage). */
#ifndef _MAC_RECORD_HEAP_H_
#define _MAC_RECORD_HEAP_H_

#include <stddef.h>
#include <CarbonCore/MacMemory.h>

#ifdef __cplusplus
extern "C" {
#endif

/* newPtr and newHandle may be NULL: a heap that only holds the blocks of a program (LaunchCFMApp's application heap) answers
   for those, and the frameworks' records stay where they are by default. */
struct MemoryRecordHeap
{
	void* ctx;
	void* (*newPtr)(void* ctx, long size);                    /* zeroed, NULL when there is no room */
	void (*disposePtr)(void* ctx, void* p);
	void** (*newHandle)(void* ctx, long size);                /* zeroed, NULL when there is no room */
	long (*setHandleSize)(void* ctx, void** h, long size);    /* 0 on success; the new bytes are zeroed */
	void (*disposeHandle)(void* ctx, void** h);
	int (*ownsPtr)(void* ctx, const void* p);
	int (*ownsHandle)(void* ctx, void** h);
	long (*handleSize)(void* ctx, void** h);                  /* the size of the block of a handle the heap owns */
};

/* NULL puts malloc back for the records made from now on. The structure is copied. */
void _MemorySetRecordHeap(const struct MemoryRecordHeap* heap);

void* _RecordNewPtr(size_t size);                  /* zeroed */
void _RecordDisposePtr(void* p);                   /* NULL is allowed */
/* Whether a block that _RecordNewPtr made is where a record made now would be: in the installed heap, or anywhere when none is installed. A
   framework that keeps a record for the life of the process (a table that low memory points to) and made it before the program's heap was
   installed makes it again when this says no, so that the program can reach it. */
int _RecordPtrInCurrentHeap(const void* p);
void** _RecordNewHandle(size_t size);              /* a handle to a zeroed block of size bytes */
int _RecordSetHandleSize(void** h, size_t size);   /* 0 on success, the block's address may change; the new bytes are zeroed */
void _RecordDisposeHandle(void** h);               /* NULL is allowed */

/* The same for a handle the Memory Manager knows (HLock, GetHandleSize and the rest work on it): with no heap installed these are
   NewHandleClear, SetHandleSize and DisposeHandle */
Handle _RecordNewMMHandle(size_t size);
int _RecordSetMMHandleSize(Handle h, size_t size);
void _RecordDisposeMMHandle(Handle h);
/* Disposes of h through the installed heap when the heap owns it, and says whether it did (0: no heap, or not one of its handles). The
   Memory Manager's DisposeHandle calls it, so that a record handle a program was given (the color table of a device from NewGDevice)
   goes back where it came from when the program disposes of it with DisposeHandle or a call built on it (DisposeCTable). */
int _RecordHeapDisposeHandle(Handle h);
/* The same for the size of h (*size) and for a new size (*err: the heap's result, 0 on success), which the Memory Manager's GetHandleSize and
   SetHandleSize ask first: 1 when the installed heap owns h and answered, 0 otherwise. A color table that QuickDraw made for a program (GetCTable)
   and the program's own handles that QuickDraw resizes (Palette2CTab) are blocks of that heap in a classic program. */
int _RecordHeapHandleSize(Handle h, long* size);
int _RecordHeapSetHandleSize(Handle h, long size, long* err);
long _RecordGetMMHandleSize(Handle h);   /* GetHandleSize; for a handle of the installed heap its size, whoever made it */

/* The size of the block of a handle, -1 when it cannot be told: with no heap installed the handles of the records are plain
   malloc blocks, which have no size to ask for, and only a handle that the Memory Manager made (a program's own) has one. With a heap installed it is _RecordGetMMHandleSize, for any handle in the heap's
   zone, whoever made it (a record or a handle of the program). Callers that read a block of a handle that may be the program's
   own (a resource) use it to stay inside the block. */
long _RecordHandleBlockSize(void** h);

#ifdef __cplusplus
}
#endif

#endif
