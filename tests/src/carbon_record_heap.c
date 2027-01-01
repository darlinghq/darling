// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
// The heap of the records that Darling's frameworks make for a program that reads them through pointers: with a heap installed
// (CarbonCore's _MemorySetRecordHeap, a private interface between Darling's frameworks, used by the classic layer for a 24-bit
// application), the regions' handles, the port and the pixel image (a handle) of a graphics world, and the window's record, title and port come from
// it and go back to it (and so do a picture, a TextEdit record with its text, a control's record and the text handle of a dialog item),
// and a record made before it was installed is released the way it was made. 32-bit only (QuickDraw and the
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
	long (*handleSize)(void *ctx, void **h);
};
extern void _MemorySetRecordHeap(const struct MemoryRecordHeap *heap);

// The offset of titleHandle in a WindowRecord: the 108 bytes of the CGrafPort, then windowKind (2), visible, hilited, goAwayFlag and spareFlag
// (1 each), strucRgn, contRgn, updateRgn, windowDefProc and dataHandle (4 each) (Inside Macintosh: Macintosh Toolbox Essentials, "Window Records")
enum { kTitleHandleAt = 108 + 2 + 4 + 5 * 4 };

#define MAX_BLOCKS 256
static struct {
	void *ptr[MAX_BLOCKS];
	void **handle[MAX_BLOCKS];
	long size[MAX_BLOCKS];
	int nptr, nhandle;
	long handle_limit;   /* a handle larger than this is refused (0: no limit), as a full heap refuses it */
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
	void **handle;
	(void)ctx;
	if (h.handle_limit && size > h.handle_limit)
		return NULL;
	handle = malloc(sizeof(void *));
	h.new_handle++;
	*handle = calloc(1, size ? size : 1);
	if (h.nhandle < MAX_BLOCKS) {
		h.size[h.nhandle] = size;
		h.handle[h.nhandle++] = handle;
	}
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
	for (int i = 0; i < h.nhandle; i++)
		if (h.handle[i] == handle)
			h.size[i] = size;
	return 0;
}
static long heap_handle_size(void *ctx, void **handle)
{
	(void)ctx;
	for (int i = 0; i < h.nhandle; i++)
		if (h.handle[i] == handle)
			return h.size[i];
	return -1;
}
static void heap_dispose_handle(void *ctx, void **handle)
{
	(void)ctx;
	h.dispose_handle++;
	for (int i = 0; i < h.nhandle; i++)
		if (h.handle[i] == handle) {
			h.size[i] = h.size[h.nhandle - 1];
			h.handle[i] = h.handle[--h.nhandle];
			break;
		}
	free(*handle);
	free(handle);
}

int main(void)
{
	const struct MemoryRecordHeap heap = { NULL, heap_new_ptr, heap_dispose_ptr, heap_new_handle, heap_set_size, heap_dispose_handle,
		heap_owns_ptr, heap_owns_handle, heap_handle_size };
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

	int ptrs = h.new_ptr, handles0 = h.new_handle, disposed0 = h.dispose_handle;
	CHECK("NewGWorld succeeds", NewGWorld(&world, 32, &bounds, NULL, NULL, 0) == noErr && world != NULL);
	CHECK("its port is a record of the heap", h.new_ptr - ptrs == 1 && heap_owns_ptr(NULL, world));
	{
		// The pixel image is a block of the Memory Manager in the program's heap (Inside Macintosh: Imaging With QuickDraw, "Offscreen
		// Graphics Worlds"), the heap's handle, not a record next to the port: writing past its end does not reach QuickDraw's records.
		PixMapHandle pm = GetGWorldPixMap(world);
		Ptr base = LockPixels(pm) ? GetPixBaseAddr(pm) : NULL;
		void **image = NULL;
		for (int i = 0; i < h.nhandle; i++)
			if (*h.handle[i] == base)
				image = h.handle[i];
		CHECK("its pixel image is the block of a handle of the heap", base != NULL && image != NULL
			&& !heap_owns_ptr(NULL, base));
		CHECK("which holds every row", image != NULL && heap_handle_size(NULL, image) >= GetPixRowBytes(pm) * 16);
		UnlockPixels(pm);
	}
	DisposeGWorld(world);
	CHECK("DisposeGWorld gives them all back", h.dispose_ptr == 1 && h.nptr == 0
		&& h.dispose_handle - disposed0 == h.new_handle - handles0 && h.nhandle == 0);
	{
		// A heap with no room for the pixel image: NewGWorld fails, as it does on a Mac when the partition is full, and gives back what it took
		Rect big = { 0, 0, 64, 64 };
		GWorldPtr none = (GWorldPtr)1;
		h.handle_limit = 4096;
		CHECK("NewGWorld fails when the heap has no room for its pixel image", NewGWorld(&none, 32, &big, NULL, NULL, 0) != noErr && none == NULL);
		CHECK("and leaves nothing in the heap", h.nptr == 0 && h.nhandle == 0);
		h.handle_limit = 0;
	}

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

	{
		// A picture: OpenPicture's handle, its growth and KillPicture
		GWorldPtr canvas = NULL;
		CGrafPtr savedPort;
		GDHandle savedDevice;
		Rect frame = { 0, 0, 8, 8 }, canvasBounds = { 0, 0, 16, 16 };
		int dh0 = h.dispose_handle;

		GetGWorld(&savedPort, &savedDevice);
		NewGWorld(&canvas, 32, &canvasBounds, NULL, NULL, 0);
		SetGWorld(canvas, NULL);
		PicHandle pic = OpenPicture(&frame);
		PaintRect(&frame);
		ClosePicture();
		SetGWorld(savedPort, savedDevice);
		CHECK("OpenPicture's handle is a handle of the heap", pic != NULL && heap_owns_handle(NULL, (void **)pic));
		{
			// the bytes are big-endian: picSize at 0, picFrame (top, left, bottom, right) at 2
			const unsigned char *bytes = pic ? (const unsigned char *)*pic : NULL;
			long size = pic ? heap_handle_size(NULL, (void **)pic) : 0;
			CHECK("the recorded bytes are in it: picSize is the low half of its size, picFrame is the frame",
				bytes != NULL && size > 10 && (bytes[0] << 8 | bytes[1]) == (size & 0xFFFF) && bytes[7] == 8 && bytes[9] == 8);
		}
		CHECK("it grew through the heap", h.set_size > 0);
		SetGWorld(canvas, NULL);
		EraseRect(&canvasBounds);
		Rect at = { 4, 4, 12, 12 };
		DrawPicture(pic, &at);
		SetGWorld(savedPort, savedDevice);
		{
			PixMapHandle pm = GetGWorldPixMap(canvas);
			unsigned char *base = (unsigned char *)GetPixBaseAddr(pm);
			long rowBytes = GetPixRowBytes(pm);
			CHECK("DrawPicture plays a picture of the heap (a black square at its destination, white outside)",
				base != NULL && base[6 * rowBytes + 6 * 4 + 1] == 0 && base[2 * rowBytes + 2 * 4 + 1] == 0xFF);
		}
		KillPicture(pic);
		CHECK("KillPicture gives the handle back to the heap", h.dispose_handle == dh0 + 1);
		DisposeGWorld(canvas);
	}

	{
		// A TextEdit record: the record and its text handle
		Rect te_rect = { 0, 0, 40, 100 };
		WindowPtr w = NewWindow(NULL, &te_rect, (ConstStr255Param)"\001w", false, documentProc, (WindowPtr)-1, true, 0);
		GrafPtr saved;

		GetPort(&saved);
		SetPort(GetWindowPort(w));
		TEHandle te = TENew(&te_rect, &te_rect);
		CHECK("TENew's record and text are handles of the heap", te != NULL && heap_owns_handle(NULL, (void **)te)
			&& heap_owns_handle(NULL, (void **)(*te)->hText));
		TESetText("Hello", 5, te);
		CHECK("the text is in the handle of the heap and teLength follows it",
			te != NULL && (*te)->teLength == 5 && heap_handle_size(NULL, (void **)(*te)->hText) == 5 && memcmp(*(*te)->hText, "Hello", 5) == 0);
		CHECK("TEGetText gives that handle", te != NULL && (Handle)TEGetText(te) == (*te)->hText);
		Handle text_handle = (*te)->hText;
		TEDispose(te);
		CHECK("TEDispose gives the record and the text back", !heap_owns_handle(NULL, (void **)te) && !heap_owns_handle(NULL, (void **)text_handle));
		SetPort(saved);
		DisposeWindow(w);
	}

	{
		// A control's record, and the text handle of a dialog item (GetDialogItem, SetDialogItemText) and the list the program gave
		Rect box = { 0, 0, 80, 200 }, button = { 10, 10, 30, 90 };
		WindowPtr w = NewWindow(NULL, &box, (ConstStr255Param)"\001w", false, documentProc, (WindowPtr)-1, true, 0);
		int p0 = h.new_ptr, dp0 = h.dispose_ptr;
		ControlHandle control = NewControl(w, &button, (ConstStr255Param)"\002OK", true, 0, 0, 1, 0 /* pushButProc */, 0);

		CHECK("NewControl's record is a record of the heap", control != NULL && h.new_ptr > p0 && heap_owns_ptr(NULL, control));
		DisposeControl(control);
		CHECK("DisposeControl gives it back", h.dispose_ptr > dp0 && !heap_owns_ptr(NULL, control));
		DisposeWindow(w);

		// the items of the list: a static text "Hello" (Inside Macintosh: Macintosh Toolbox Essentials, "Item List Resources")
		static const unsigned char ditl[] = { 0, 0, 0, 0, 0, 0, 0, 5, 0, 5, 0, 20, 0, 60, 8, 5, 'H', 'e', 'l', 'l', 'o', 0 };
		Handle items = NewHandle(sizeof ditl);
		memcpy(*items, ditl, sizeof ditl);
		Rect dbox = { 0, 0, 60, 120 };
		DialogPtr dialog = NewDialog(NULL, &dbox, (ConstStr255Param)"\000", false, dBoxProc, (WindowPtr)-1, false, 0, items);
		short type = 0;
		Handle item = NULL;
		Rect ibox;
		Str255 text;

		CHECK("NewDialog succeeds", dialog != NULL);
		GetDialogItem(dialog, 1, &type, &item, &ibox);
		CHECK("a static text item's handle is a handle of the heap, with the text",
			item != NULL && (type & 0x7F) == statText && heap_owns_handle(NULL, (void **)item) && heap_handle_size(NULL, (void **)item) == 5
			&& memcmp(*item, "Hello", 5) == 0);
		GetDialogItemText(item, text);
		CHECK("GetDialogItemText reads it", text[0] == 5 && memcmp(text + 1, "Hello", 5) == 0);
		SetDialogItemText(item, (ConstStr255Param)"\007Goodbye");
		CHECK("SetDialogItemText resizes it through the heap", heap_handle_size(NULL, (void **)item) == 7 && memcmp(*item, "Goodbye", 7) == 0);
		DisposeDialog(dialog);
		CHECK("DisposeDialog gives the text back (the list the program gave is Carbon's: it goes back the way it was made)",
			!heap_owns_handle(NULL, (void **)item));
	}

	{
		// a device made with NewGDevice(0, -1): a program may replace its pixel map's color table, disposing of the one the device came
		// with, with DisposeCTable (Inside Macintosh: Imaging With QuickDraw, "Graphics Devices") or with DisposeHandle, which
		// DisposeCTable is built on (the Memory Manager disposes of any handle)
		GDHandle gd = NewGDevice(0, -1);
		CTabHandle table = gd && *gd && (**gd).gdPMap && *(**gd).gdPMap ? (**(**gd).gdPMap).pmTable : NULL;
		int dh0 = h.dispose_handle;

		CHECK("NewGDevice's color table is a handle of the heap", table != NULL && heap_owns_handle(NULL, (void **)table));
		DisposeCTable(table);
		CHECK("DisposeCTable gives it back to the heap", h.dispose_handle == dh0 + 1 && !heap_owns_handle(NULL, (void **)table));
		if (gd && *gd && (**gd).gdPMap && *(**gd).gdPMap)
			(**(**gd).gdPMap).pmTable = GetCTable(8);
		DisposeGDevice(gd);

		RgnHandle mine = NewRgn();
		dh0 = h.dispose_handle;
		CHECK("a region's handle is a handle of the heap", mine != NULL && heap_owns_handle(NULL, (void **)mine));
		DisposeHandle((Handle)mine);
		CHECK("DisposeHandle gives a handle of the heap back to the heap", h.dispose_handle == dh0 + 1 && MemError() == noErr
			&& !heap_owns_handle(NULL, (void **)mine));
	}

	_MemorySetRecordHeap(NULL);
	int handles = h.new_handle;
	rgn = NewRgn();
	CHECK("with the heap taken away a region is made with malloc", h.new_handle == handles);
	DisposeRgn(rgn);

	printf("%s carbon_record_heap checks=%d failures=%d\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
