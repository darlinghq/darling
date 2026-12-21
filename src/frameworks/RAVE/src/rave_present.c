/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-only */
/* The end of a frame: the pixels of the draw context's buffer, written into the memory of the device in its pixel
   format. "Drawing to memory always occurs in the native pixel format of the platform" ("Specifying a Virtual
   Device"); the pixel types of the engine are the 16 bit and 32 bit ones of RAVE.h: kQAPixel_RGB16 and
   kQAPixel_ARGB16 are x/a:1 r:5 g:5 b:5, kQAPixel_RGB32 and kQAPixel_ARGB32 are a:8 r:8 g:8 b:8 with the high byte
   not used for RGB32. All of them are big endian words, as the PowerPC stores them.

   The render buffer holds the bytes alpha, red, green, blue of each pixel, the top row first.

   The device is the memory of a memory device, or the pixel map of a GDevice (rave_gdevice.c: the frame is written into
   the screen's memory at the context's global rectangle, inside the optional clip region). A scaled context
   (kQAContext_Scale) renders at the size of its first rectangle and is shown in its second: a source box is averaged
   when the frame is made smaller, and a pixel repeated when it is made larger. */
#include "rave_private.h"

#include <stdint.h>

static void put_pixel(unsigned char *dest, TQAImagePixelType type, const unsigned char *argb)
{
	unsigned a = argb[0], r = argb[1], g = argb[2], b = argb[3];

	switch (type) {
		case kQAPixel_ARGB32:
			dest[0] = (unsigned char) a;
			dest[1] = (unsigned char) r;
			dest[2] = (unsigned char) g;
			dest[3] = (unsigned char) b;
			break;
		case kQAPixel_RGB32:
			dest[0] = 0;
			dest[1] = (unsigned char) r;
			dest[2] = (unsigned char) g;
			dest[3] = (unsigned char) b;
			break;
		default: {
			unsigned word = ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3);

			if (type == kQAPixel_ARGB16 && a >= 128)
				word |= 0x8000;
			dest[0] = (unsigned char) (word >> 8);
			dest[1] = (unsigned char) word;
			break;
		}
	}
}

static size_t pixel_bytes(TQAImagePixelType type)
{
	return (type == kQAPixel_RGB16 || type == kQAPixel_ARGB16) ? 2 : 4;
}

static void get_pixel(TQAImagePixelType type, const unsigned char *src, unsigned char *argb)
{
	unsigned word;

	if (pixel_bytes(type) == 4) {
		argb[0] = type == kQAPixel_ARGB32 ? src[0] : 255;
		argb[1] = src[1];
		argb[2] = src[2];
		argb[3] = src[3];
		return;
	}
	word = ((unsigned) src[0] << 8) | src[1];
	argb[0] = (type == kQAPixel_ARGB16 && !(word & 0x8000)) ? 0 : 255;
	argb[1] = (unsigned char) ((((word >> 10) & 31) << 3) | (((word >> 10) & 31) >> 2));
	argb[2] = (unsigned char) ((((word >> 5) & 31) << 3) | (((word >> 5) & 31) >> 2));
	argb[3] = (unsigned char) (((word & 31) << 3) | ((word & 31) >> 2));
}

TQAImagePixelType rave_device_pixel_type(const struct rave_context *c)
{
	struct rave_screen screen;

	if (c->device.deviceType == kQADeviceMemory)
		return c->device.device.memoryDevice.pixelType;
	if (rave_screen_describe(c->device.device.gDevice, &screen) == kQANoErr)
		return screen.type;
	return kQAPixel_RGB32;
}

void rave_pixels_to_device(const struct rave_context *c, TQAImagePixelType type, unsigned char *dest)
{
	size_t n = (size_t) c->width * (size_t) c->height, i, bytes = pixel_bytes(type);

	for (i = 0; i < n; i++)
		put_pixel(dest + i * bytes, type, c->buffer + i * 4);
}

void rave_pixels_from_device(struct rave_context *c, TQAImagePixelType type, const unsigned char *source)
{
	size_t n = (size_t) c->width * (size_t) c->height, i, bytes = pixel_bytes(type);

	for (i = 0; i < n; i++)
		get_pixel(type, source + i * bytes, c->buffer + i * 4);
}

/* The pixel of the destination at (dx, dy), from the frame: the frame's pixel, or the mean of the box of frame pixels
   that the destination pixel covers */
static void sample(const struct rave_context *c, long dx, long dy, long dw, long dh, unsigned char *argb)
{
	long x0 = dx * c->width / dw, x1 = (dx + 1) * c->width / dw, y0 = dy * c->height / dh,
		y1 = (dy + 1) * c->height / dh, x, y, count;
	unsigned sum[4] = { 0, 0, 0, 0 };

	if (x1 <= x0) x1 = x0 + 1;
	if (y1 <= y0) y1 = y0 + 1;
	for (y = y0; y < y1; y++) {
		for (x = x0; x < x1; x++) {
			const unsigned char *p = c->buffer + ((size_t) y * (size_t) c->width + (size_t) x) * 4;

			sum[0] += p[0]; sum[1] += p[1]; sum[2] += p[2]; sum[3] += p[3];
		}
	}
	count = (x1 - x0) * (y1 - y0);
	argb[0] = (unsigned char) (sum[0] / (unsigned) count);
	argb[1] = (unsigned char) (sum[1] / (unsigned) count);
	argb[2] = (unsigned char) (sum[2] / (unsigned) count);
	argb[3] = (unsigned char) (sum[3] / (unsigned) count);
}

TQAError rave_present(struct rave_context *c, const TQARect *modified)
{
	const TQAClip *clip = NULL;
	struct rave_screen screen;
	TQARect visible, area;
	long dw = c->dest.right - c->dest.left, dh = c->dest.bottom - c->dest.top, x, y;
	size_t bytes;

	if (c->device.deviceType == kQADeviceMemory) {
		const TQADeviceMemory *m = &c->device.device.memoryDevice;

		screen.base = m->baseAddr;
		screen.rowBytes = m->rowBytes;
		screen.type = m->pixelType;
		screen.bounds.left = 0; screen.bounds.right = m->width;
		screen.bounds.top = 0; screen.bounds.bottom = m->height;
	} else {
		/* the pixel map is looked at again every frame: the program may have changed the depth of the screen */
		if (rave_screen_describe(c->device.device.gDevice, &screen) != kQANoErr)
			return kQAError;
		clip = &c->clip;
	}
	bytes = pixel_bytes(screen.type);

	/* the part of the destination that is written: the modified rectangle (in the frame's coordinates, so only for a frame
	   that is not scaled), the device's memory and the clip's bounds */
	area = c->dest;
	if (modified != NULL && !c->scaled) {
		if (c->dest.left + modified->left > area.left) area.left = c->dest.left + modified->left;
		if (c->dest.top + modified->top > area.top) area.top = c->dest.top + modified->top;
		if (c->dest.left + modified->right < area.right) area.right = c->dest.left + modified->right;
		if (c->dest.top + modified->bottom < area.bottom) area.bottom = c->dest.top + modified->bottom;
	}
	visible = screen.bounds;
	if (clip != NULL)
		rave_clip_bounds(clip, &visible);
	if (area.left < visible.left) area.left = visible.left;
	if (area.top < visible.top) area.top = visible.top;
	if (area.right > visible.right) area.right = visible.right;
	if (area.bottom > visible.bottom) area.bottom = visible.bottom;

	for (y = area.top; y < area.bottom; y++) {
		unsigned char *dest = screen.base + (size_t) (y - screen.bounds.top) * (size_t) screen.rowBytes +
			(size_t) (area.left - screen.bounds.left) * bytes;
		long fy = y - c->dest.top;
		int rect_clip = clip == NULL || rave_clip_is_rect(clip);

		for (x = area.left; x < area.right; x++, dest += bytes) {
			unsigned char argb[4];

			if (!rect_clip && !rave_clip_contains(clip, x, y))
				continue;
			if (c->scaled) {
				sample(c, x - c->dest.left, fy, dw, dh, argb);
			} else {
				const unsigned char *p = c->buffer + ((size_t) fy * (size_t) c->width + (size_t) (x - c->dest.left)) * 4;

				argb[0] = p[0]; argb[1] = p[1]; argb[2] = p[2]; argb[3] = p[3];
			}
			put_pixel(dest, screen.type, argb);
		}
	}
	return kQANoErr;
}
