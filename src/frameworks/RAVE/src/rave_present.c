/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-only */
/* The end of a frame: the pixels of the draw context's buffer, written into the memory of the device in its pixel
   format. "Drawing to memory always occurs in the native pixel format of the platform" ("Specifying a Virtual
   Device"); the pixel types of the engine are the 16 bit and 32 bit ones of RAVE.h: kQAPixel_RGB16 and
   kQAPixel_ARGB16 are x/a:1 r:5 g:5 b:5, kQAPixel_RGB32 and kQAPixel_ARGB32 are a:8 r:8 g:8 b:8 with the high byte
   not used for RGB32. All of them are big endian words, as the PowerPC stores them.

   The render buffer holds the bytes alpha, red, green, blue of each pixel, the top row first. */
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

TQAError rave_present(struct rave_context *c, const TQARect *modified)
{
	const TQADeviceMemory *m = &c->device.device.memoryDevice;
	size_t bytes = (m->pixelType == kQAPixel_RGB16 || m->pixelType == kQAPixel_ARGB16) ? 2 : 4;
	long left = 0, top = 0, right = c->width, bottom = c->height, x, y;

	/* the modified rectangle is in the coordinates of the draw context and limits what is written */
	if (modified != NULL) {
		if (modified->left > left) left = modified->left;
		if (modified->top > top) top = modified->top;
		if (modified->right < right) right = modified->right;
		if (modified->bottom < bottom) bottom = modified->bottom;
	}
	for (y = top; y < bottom; y++) {
		const unsigned char *source = c->buffer + ((size_t) y * (size_t) c->width + (size_t) left) * 4;
		unsigned char *dest = (unsigned char *) m->baseAddr + (size_t) (c->rect.top + y) * (size_t) m->rowBytes +
			(size_t) (c->rect.left + left) * bytes;

		for (x = left; x < right; x++, source += 4, dest += bytes)
			put_pixel(dest, m->pixelType, source);
	}
	return kQANoErr;
}
