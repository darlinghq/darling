/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-only */
/* A Mac OS graphics device (GDHandle) as a place for a draw context to draw into.

   RAVE draws into a screen device straight into its pixels ("Specifying a Virtual Device": a GDevice device is a
   graphics device of QuickDraw, the context's rectangle is in its coordinates, and the optional clip is a QuickDraw
   region). The memory of the device is what the pixel map of the device says: its base address, row size, pixel size and
   bounds (Imaging With QuickDraw: "Graphics Devices", "Pixel Maps"). A program of the classic Mac OS that draws into
   the memory of the screen is the same case as this one: the classic screen of Darling takes writes into it into the
   windows that show it, so a frame written here is shown the way any direct write to the screen is.

   The records are read at their documented layouts, which are those of 68k alignment (two byte packing), and only the
   fields below are used. A device with no base address (the pixel map of a screen of a program that is not of the
   direct-screen era) has no memory to draw into, and the engine says it cannot draw into it. */
#include "rave_private.h"

#pragma pack(push, 2)
struct rave_rect { short top, left, bottom, right; };

struct rave_gdevice {
	short gdRefNum, gdID, gdType;
	void *gdITable;
	short gdResPref;
	void *gdSearchProc, *gdCompProc;
	short gdFlags;
	void **gdPMap;
	long gdRefCon;
	void **gdNextGD;
	struct rave_rect gdRect;
};

struct rave_pixmap {
	void *baseAddr;
	short rowBytes;
	struct rave_rect bounds;
	short pmVersion, packType;
	long packSize;
	long hRes, vRes;
	short pixelType, pixelSize;
};

struct rave_region {
	short rgnSize;
	struct rave_rect rgnBBox;
};

struct rave_point { short v, h; };
#pragma pack(pop)

/* QuickDraw (ApplicationServices) */
extern unsigned char PtInRgn(struct rave_point pt, void **rgn);

TQAError rave_screen_describe(void **gdevice, struct rave_screen *screen)
{
	const struct rave_gdevice *device;
	const struct rave_pixmap *pixmap;

	if (gdevice == NULL || (device = *gdevice) == NULL || device->gdPMap == NULL || (pixmap = *device->gdPMap) == NULL)
		return kQAParamErr;
	/* only a device whose pixels are 16 or 32 bit direct color can be drawn into */
	if (pixmap->pixelSize == 32)
		screen->type = kQAPixel_RGB32;
	else if (pixmap->pixelSize == 16)
		screen->type = kQAPixel_RGB16;
	else
		return kQANotSupported;
	if (pixmap->baseAddr == NULL)
		return kQANotSupported;
	screen->base = pixmap->baseAddr;
	screen->rowBytes = pixmap->rowBytes & 0x3FFF;
	screen->bounds.left = pixmap->bounds.left;
	screen->bounds.right = pixmap->bounds.right;
	screen->bounds.top = pixmap->bounds.top;
	screen->bounds.bottom = pixmap->bounds.bottom;
	return kQANoErr;
}

static const struct rave_region *region_of(const TQAClip *clip)
{
	if (clip == NULL || clip->clipType != kQAClipRgn || clip->clip.clipRgn == NULL)
		return NULL;
	return *clip->clip.clipRgn;
}

/* A region of 10 bytes is its bounding box and nothing else, a rectangle */
int rave_clip_is_rect(const TQAClip *clip)
{
	const struct rave_region *region = region_of(clip);

	return region == NULL || region->rgnSize <= 10;
}

void rave_clip_bounds(const TQAClip *clip, TQARect *bounds)
{
	const struct rave_region *region = region_of(clip);

	if (region == NULL)
		return;
	if (region->rgnBBox.left > bounds->left) bounds->left = region->rgnBBox.left;
	if (region->rgnBBox.top > bounds->top) bounds->top = region->rgnBBox.top;
	if (region->rgnBBox.right < bounds->right) bounds->right = region->rgnBBox.right;
	if (region->rgnBBox.bottom < bounds->bottom) bounds->bottom = region->rgnBBox.bottom;
}

int rave_clip_contains(const TQAClip *clip, long x, long y)
{
	struct rave_point pt;

	if (region_of(clip) == NULL || rave_clip_is_rect(clip))
		return 1;
	pt.h = (short) x;
	pt.v = (short) y;
	return PtInRgn(pt, clip->clip.clipRgn) != 0;
}
