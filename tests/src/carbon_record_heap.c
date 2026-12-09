// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
// The heap of the records that Darling's frameworks make for a program that reads them through pointers: with a heap installed
// (CarbonCore's _MemorySetRecordHeap, a private interface between Darling's frameworks, used by the classic layer for a 24-bit
// application), the regions' handles, the pixels and ports of a graphics world, and the window's record, title and port come from
// it and go back to it, and a record made before it was installed is released the way it was made. 32-bit only (QuickDraw and the
// Window Manager of Carbon are not in 64-bit).
// Build: guest-cc.sh -a i386 -o carbon_record_heap carbon_record_heap.c -framework Carbon
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct MemoryRecordHeap {
	void *ctx;
	void *(*newPtr)(void *ctx, long size);
	void (*disposePtr)(void *ctx, void *p);
	void **(*newHandle)(void *ctx, long size);
	long (*setHandleSize)(void *ctx, void **h, long size);
	void (*disposeHandle)(void *ctx, void **h);
	int (*ownsPtr)(void *ctx, const void *p);
	int (*ownsHandle)(void *ctx, void **h);
};
extern void _MemorySetRecordHeap(const struct MemoryRecordHeap *heap);

// The offset of titleHandle in a WindowRecord: the 108 bytes of the CGrafPort, then windowKind (2), visible, hilited, goAwayFlag and spareFlag
// (1 each), strucRgn, contRgn, updateRgn, windowDefProc and dataHandle (4 each) (Inside Macintosh: Macintosh Toolbox Essentials, "Window Records")
enum { kTitleHandleAt = 108 + 2 + 4 + 5 * 4 };

#define MAX_BLOCKS 256
static struct {
	void *ptr[MAX_BLOCKS];
	void **handle[MAX_BLOCKS];
	int nptr, nhandle;
	int new_ptr, dispose_ptr, new_handle, set_size, dispose_handle;
} h;
static int failures, checks;

#define CHECK(what, cond) do { checks++; if (!(cond)) { failures++; printf("FAIL: %s\n", what); } } while (0)

static void *heap_new_ptr(void *ctx, long size)
{
	void *p = calloc(1, size ? size : 1);
	(void)ctx;
	h.new_ptr++;
	if (p && h.nptr < MAX_BLOCKS)
		h.ptr[h.nptr++] = p;
	return p;
}
static int heap_owns_ptr(void *ctx, const void *p)
{
	(void)ctx;
	for (int i = 0; i < h.nptr; i++)
		if (h.ptr[i] == p)
			return 1;
	return 0;
}
static void heap_dispose_ptr(void *ctx, void *p)
{
	(void)ctx;
	h.dispose_ptr++;
	for (int i = 0; i < h.nptr; i++)
		if (h.ptr[i] == p) {
			h.ptr[i] = h.ptr[--h.nptr];
			break;
		}
	free(p);
}
static void **heap_new_handle(void *ctx, long size)
{
	void **handle = malloc(sizeof(void *));
	(void)ctx;
	h.new_handle++;
	*handle = calloc(1, size ? size : 1);
	if (h.nhandle < MAX_BLOCKS)
		h.handle[h.nhandle++] = handle;
	return handle;
}
static int heap_owns_handle(void *ctx, void **handle)
{
	(void)ctx;
	for (int i = 0; i < h.nhandle; i++)
		if (h.handle[i] == handle)
			return 1;
	return 0;
}
static long heap_set_size(void *ctx, void **handle, long size)
{
	void *block = realloc(*handle, size);
	(void)ctx;
	h.set_size++;
	if (!block)
		return -108;
	*handle = block;
	return 0;
}
static void heap_dispose_handle(void *ctx, void **handle)
{
	(void)ctx;
	h.dispose_handle++;
	for (int i = 0; i < h.nhandle; i++)
		if (h.handle[i] == handle) {
			h.handle[i] = h.handle[--h.nhandle];
			break;
		}
	free(*handle);
	free(handle);
}

int main(void)
{
	const struct MemoryRecordHeap heap = { NULL, heap_new_ptr, heap_dispose_ptr, heap_new_handle, heap_set_size, heap_dispose_handle,
		heap_owns_ptr, heap_owns_handle };
	RgnHandle before = NewRgn();   /* made with no heap */
	GWorldPtr world = NULL;
	Rect r = { 10, 20, 40, 60 }, bounds = { 0, 0, 16, 16 };

	_MemorySetRecordHeap(&heap);
	DisposeRgn(before);
	CHECK("a region made before the heap is released without it", h.dispose_handle == 0 && h.dispose_ptr == 0);

	RgnHandle rgn = NewRgn(), part = NewRgn(), acc = NewRgn();
	CHECK("NewRgn takes its handle from the heap", rgn && part && acc && h.new_handle == 3 && heap_owns_handle(NULL, (void **)rgn));
	CHECK("the block starts with rgnSize 10 and the bounding box", rgn && *(unsigned short *)*rgn == 10);
	RectRgn(rgn, &r);
	{
		short *bbox = (short *)((char *)*rgn + 2);
		CHECK("RectRgn writes the header the program reads through the handle", bbox[0] == 10 && bbox[1] == 20 && bbox[2] == 40 && bbox[3] == 60);
	}
	for (int i = 0; i < 20; i++) {   /* more rectangles than a new region has room for */
		Rect cell = { (short)(i * 4), (short)(i * 4), (short)(i * 4 + 2), (short)(i * 4 + 2) };
		RectRgn(part, &cell);
		UnionRgn(acc, part, acc);
	}
	CHECK("a region that grows is resized through the heap", h.set_size > 0 && heap_owns_handle(NULL, (void **)acc));
	{
		short *bbox = (short *)((char *)*acc + 2);
		CHECK("and keeps its header", bbox[0] == 0 && bbox[1] == 0 && bbox[2] == 78 && bbox[3] == 78);
	}
	DisposeRgn(rgn);
	DisposeRgn(part);
	DisposeRgn(acc);
	CHECK("DisposeRgn gives the handles back to the heap", h.dispose_handle == 3 && h.nhandle == 0);

	int ptrs = h.new_ptr;
	CHECK("NewGWorld succeeds", NewGWorld(&world, 32, &bounds, NULL, NULL, 0) == noErr && world != NULL);
	CHECK("its port and its pixels are records of the heap", h.new_ptr - ptrs == 2 && heap_owns_ptr(NULL, world)
		&& heap_owns_ptr(NULL, GetPixBaseAddr(GetGWorldPixMap(world))));
	DisposeGWorld(world);
	CHECK("DisposeGWorld gives both back", h.dispose_ptr == 2 && h.nptr == 0);

	{
		Rect wr = { 50, 50, 150, 150 };
		int p0 = h.new_ptr, hd0 = h.new_handle, dp0 = h.dispose_ptr, dh0 = h.dispose_handle;
		WindowPtr w = NewWindow(NULL, &wr, (ConstStr255Param)"\006Title", true, documentProc, (WindowPtr)-1, true, 0);
		CHECK("NewWindow succeeds", w != NULL);
		CHECK("the window's record is a record of the heap", w != NULL && h.new_ptr > p0 && heap_owns_ptr(NULL, w));
		CHECK("its title handle is a handle of the heap", w != NULL && heap_owns_handle(NULL, *(void ***)((char *)w + kTitleHandleAt)));
		CHECK("so are its pixels", w != NULL && heap_owns_ptr(NULL, GetPixBaseAddr(GetPortPixMap(GetWindowPort(w)))));
		DisposeWindow(w);
		CHECK("DisposeWindow gives everything back to the heap", h.dispose_ptr - dp0 == h.new_ptr - p0 && h.dispose_handle - dh0 == h.new_handle - hd0
			&& h.nptr == 0 && h.nhandle == 0);
	}

	_MemorySetRecordHeap(NULL);
	int handles = h.new_handle;
	rgn = NewRgn();
	CHECK("with the heap taken away a region is made with malloc", h.new_handle == handles);
	DisposeRgn(rgn);

	printf("%s carbon_record_heap checks=%d failures=%d\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
