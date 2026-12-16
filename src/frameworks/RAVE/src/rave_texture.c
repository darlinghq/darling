/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-only */
/* Textures of the engine. QATextureNew takes the image of a texture (and the smaller images of its mipmap levels when
   kQATexture_Mipmap is set), in one of the 16 and 32 bit pixel types, and the engine keeps a copy as 8 bit RGBA. A
   texture is not tied to a draw context: the draw contexts upload it into their own OpenGL contexts when they first
   draw with it (rave_render.c).

   Sources: "Inside Macintosh: QuickDraw 3D RAVE", QATextureNew, QATextureDetach, QATextureDelete and the texture flag
   constants (kQATexture_Mipmap, kQATexture_FlipOrigin, ...), "Using a Texture Map Alpha Channel" (the alpha of
   kQAPixel_ARGB16 is bit 15, that of kQAPixel_ARGB32 bits 31 to 24). GUESS: the sizes of a texture are powers of two
   and the levels of a mipmap halve down to 1 by 1; the docs I read do not give the error for other sizes. */
#include "rave_private.h"

#include <stdlib.h>
#include <string.h>

static unsigned long next_serial = 1;

static int is_power_of_two(long n)
{
	return n > 0 && (n & (n - 1)) == 0;
}

/* One pixel of the program's image as the bytes red, green, blue, alpha */
static int convert_pixel(TQAImagePixelType type, const unsigned char *p, unsigned char *rgba)
{
	unsigned word;

	switch (type) {
		case kQAPixel_ARGB32:
			rgba[0] = p[1]; rgba[1] = p[2]; rgba[2] = p[3]; rgba[3] = p[0];
			return 1;
		case kQAPixel_RGB32:
			rgba[0] = p[1]; rgba[1] = p[2]; rgba[2] = p[3]; rgba[3] = 255;
			return 1;
		case kQAPixel_RGB16:
		case kQAPixel_ARGB16:
			word = ((unsigned) p[0] << 8) | p[1];
			rgba[0] = (unsigned char) (((word >> 10) & 31) * 255 / 31);
			rgba[1] = (unsigned char) (((word >> 5) & 31) * 255 / 31);
			rgba[2] = (unsigned char) ((word & 31) * 255 / 31);
			rgba[3] = (type == kQAPixel_ARGB16 && !(word & 0x8000)) ? 0 : 255;
			return 1;
		default:
			return 0;
	}
}

void rave_texture_free(TQATexture *texture)
{
	int i;

	if (texture == NULL)
		return;
	for (i = 0; i < RAVE_MAX_LEVELS; i++)
		free(texture->rgba[i]);
	free(texture);
}

/* The images of a texture or bitmap in 8 bit RGBA, `levels` of them; the sizes of the levels are those of the first one
   halved, down to 1 */
static TQAError make_image(unsigned long flags, int reverse_rows, TQAImagePixelType pixelType, const TQAImage images[], int levels,
	TQATexture **newTexture)
{
	TQATexture *t;
	size_t bytes = (pixelType == kQAPixel_RGB16 || pixelType == kQAPixel_ARGB16) ? 2 : 4;
	int i;
	long x, y;

	t = calloc(1, sizeof *t);
	if (t == NULL)
		return kQAOutOfMemory;
	t->serial = next_serial++;
	t->flags = flags;
	t->levels = levels;
	for (i = 0; i < levels; i++) {
		long w = images[0].width >> i, h = images[0].height >> i;
		const TQAImage *image = &images[i];

		if (w < 1) w = 1;
		if (h < 1) h = 1;
		if (image->pixmap == NULL || image->width != w || image->height != h || image->rowBytes < (long) (w * bytes)) {
			rave_texture_free(t);
			return kQAParamErr;
		}
		t->width[i] = w;
		t->height[i] = h;
		t->rgba[i] = malloc((size_t) w * (size_t) h * 4);
		if (t->rgba[i] == NULL) {
			rave_texture_free(t);
			return kQAOutOfMemory;
		}
		for (y = 0; y < h; y++) {
			/* the first row of the OpenGL image is the one at v = 0 (a texture) or the top one (a bitmap); reverse_rows says that
			   the first row in memory is not that one */
			long row = reverse_rows ? h - 1 - y : y;
			const unsigned char *source = (const unsigned char *) image->pixmap + (size_t) row * (size_t) image->rowBytes;

			for (x = 0; x < w; x++)
				convert_pixel(pixelType, source + (size_t) x * bytes, t->rgba[i] + ((size_t) y * (size_t) w + (size_t) x) * 4);
		}
	}
	*newTexture = t;
	return kQANoErr;
}

TQAError rave_texture_new(unsigned long flags, TQAImagePixelType pixelType, const TQAImage images[],
	TQATexture **newTexture)
{
	int levels = 1;

	if (newTexture == NULL)
		return kQAParamErr;
	*newTexture = NULL;
	if (images == NULL || images[0].pixmap == NULL)
		return kQAParamErr;
	if (pixelType != kQAPixel_RGB16 && pixelType != kQAPixel_ARGB16 && pixelType != kQAPixel_RGB32 &&
		pixelType != kQAPixel_ARGB32)
		return kQANotSupported;
	if (!is_power_of_two(images[0].width) || !is_power_of_two(images[0].height) || images[0].width > 2048 ||
		images[0].height > 2048)
		return kQAParamErr;
	if (flags & kQATexture_Mipmap) {
		long size = images[0].width > images[0].height ? images[0].width : images[0].height;

		for (levels = 1; size > 1; size >>= 1)
			levels++;
	}
	/* Apple's TN1125 (Texture Mapping with RAVE, public) ("a (u,v) coordinate of 0,0 is in the lower left corner of the texture map"): the image in memory
	   is top row first, as a QuickDraw pixel map is, so v = 0 is its last row, unless kQATexture_FlipOrigin says the image is
	   stored with the lower row first. */
	return make_image(flags, !(flags & kQATexture_FlipOrigin), pixelType, images, levels, newTexture);
}

/* A bitmap is one image of any size (the sizes of a texture are limited to powers of two; a bitmap is drawn at a vertex
   and has no mipmaps). GUESS: the largest bitmap is 4096 by 4096 */
TQAError rave_bitmap_new(unsigned long flags, TQAImagePixelType pixelType, const TQAImage *image, TQABitmap **newBitmap)
{
	TQATexture *t = NULL;
	TQABitmap *b;
	TQAError error;

	if (newBitmap == NULL)
		return kQAParamErr;
	*newBitmap = NULL;
	if (image == NULL || image->pixmap == NULL || image->width <= 0 || image->height <= 0 || image->width > 4096 ||
		image->height > 4096)
		return kQAParamErr;
	if (pixelType != kQAPixel_RGB16 && pixelType != kQAPixel_ARGB16 && pixelType != kQAPixel_RGB32 &&
		pixelType != kQAPixel_ARGB32)
		return kQANotSupported;
	/* a bitmap is drawn with its top row at the vertex: kQABitmap_FlipOrigin says it is stored bottom up */
	error = make_image(flags, (flags & kQABitmap_FlipOrigin) != 0, pixelType, image, 1, &t);
	if (error != kQANoErr)
		return error;
	b = calloc(1, sizeof *b);
	if (b == NULL) {
		rave_texture_free(t);
		return kQAOutOfMemory;
	}
	b->image = *t;
	free(t);
	*newBitmap = b;
	return kQANoErr;
}

void rave_bitmap_free(TQABitmap *bitmap)
{
	int i;

	if (bitmap == NULL)
		return;
	for (i = 0; i < RAVE_MAX_LEVELS; i++)
		free(bitmap->image.rgba[i]);
	free(bitmap);
}
