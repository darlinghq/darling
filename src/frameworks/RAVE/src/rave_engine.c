/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-only */
/* The engine registry of QuickDraw 3D RAVE: finding an engine for a device, asking it what it can do, and creating
   and deleting draw contexts. There is one engine, the OpenGL one, registered as the default (preferred) engine
   of every device it can draw into.

   Sources: "Inside Macintosh: QuickDraw 3D RAVE" (Apple, 1996), the routines of the chapter "QuickDraw 3D RAVE
   Reference" and "Using QuickDraw 3D RAVE"; RAVE.h of the QuickDraw 3D SDK for the constants. */
#include "rave_private.h"

#include <stdlib.h>
#include <string.h>

/* The engine. The pointer a program holds is the address of this record; QAEngineEnable and QAEngineDisable
   switch it off for the discovery calls. */
struct TQAEngine {
	long vendor, engine;
	int enabled;
	const char *name;
};

static struct TQAEngine opengl_engine = { kQAVendor_Apple, kQAEngine_AppleSW, 1, "Darling OpenGL software rasterizer" };

/* The pixel types of a draw context (bit n is TQAImagePixelType n, GUESS: the docs do not say how the "types allowed"
   response is encoded; a mask by pixel type number is the natural reading of "all the types supported") */
#define DRAW_PIXEL_TYPES ((1u << kQAPixel_RGB16) | (1u << kQAPixel_ARGB16) | (1u << kQAPixel_RGB32) | (1u << kQAPixel_ARGB32))

static TQAError rave_check_pixel_type(TQAImagePixelType type)
{
	switch (type) {
		case kQAPixel_RGB16:
		case kQAPixel_ARGB16:
		case kQAPixel_RGB32:
		case kQAPixel_ARGB32:
			return kQANoErr;
		default:
			return kQANotSupported;
	}
}

/* A NULL device asks for the engines whatever the device ("QADeviceGetFirstEngine": the device is optional), which is how a
   program looks for the software engine before it has a device to draw into */
TQAEngine *QADeviceGetFirstEngine(const TQADevice *device)
{
	if (!opengl_engine.enabled || (device != NULL && QAEngineCheckDevice(&opengl_engine, device) != kQANoErr))
		return NULL;
	return &opengl_engine;
}

/* There is one engine, so there is never a next one */
TQAEngine *QADeviceGetNextEngine(const TQADevice *device, const TQAEngine *currentEngine)
{
	(void) device;
	(void) currentEngine;
	return NULL;
}

TQAError QAEngineCheckDevice(const TQAEngine *engine, const TQADevice *device)
{
	if (engine != &opengl_engine || device == NULL)
		return kQAParamErr;
	switch (device->deviceType) {
		case kQADeviceMemory: {
			const TQADeviceMemory *m = &device->device.memoryDevice;
			if (m->baseAddr == NULL || m->width <= 0 || m->height <= 0 || m->rowBytes <= 0)
				return kQAParamErr;
			return rave_check_pixel_type(m->pixelType);
		}
		case kQADeviceGDevice: {
			struct rave_screen screen;
			TQAError error = rave_screen_describe(device->device.gDevice, &screen);

			return error;
		}
		default:
			return kQANotSupported;
	}
}

TQAError QAEngineGestalt(const TQAEngine *engine, TQAGestaltSelector selector, void *response)
{
	if (engine != &opengl_engine || response == NULL)
		return kQAParamErr;
	switch (selector) {
		case kQAGestalt_OptionalFeatures:
			*(unsigned long *) response = kQAOptional_DeepZ | kQAOptional_Texture | kQAOptional_TextureColor | kQAOptional_Blend |
				kQAOptional_BlendAlpha | kQAOptional_ChannelMask | kQAOptional_ZBufferMask | kQAOptional_FogDepth |
				kQAOptional_AlphaTest | kQAOptional_NoClear | kQAOptional_BufferComposite;
			return kQANoErr;
		case kQAGestalt_FastFeatures:
			*(unsigned long *) response = kQAFast_Line | kQAFast_Gouraud | kQAFast_Texture | kQAFast_Blend |
				kQAFast_FogDepth | kQAFast_BitmapScale | kQAFast_DrawContextScale;
			return kQANoErr;
		case kQAGestalt_VendorID:
			*(long *) response = engine->vendor;
			return kQANoErr;
		case kQAGestalt_EngineID:
			*(long *) response = engine->engine;
			return kQANoErr;
		case kQAGestalt_Revision:
			*(long *) response = 1;
			return kQANoErr;
		case kQAGestalt_ASCIINameLength:
			*(long *) response = (long) strlen(engine->name);
			return kQANoErr;
		case kQAGestalt_ASCIIName:
			strcpy((char *) response, engine->name);
			return kQANoErr;
		case kQAGestalt_TextureMemory:
		case kQAGestalt_FastTextureMemory:
			/* the textures are in the host's memory: report a size that does not limit a program */
			*(unsigned long *) response = 64ul * 1024 * 1024;
			return kQANoErr;
		case kQAGestalt_DrawContextPixelTypesAllowed:
		case kQAGestalt_DrawContextPixelTypesPreferred:
			*(unsigned long *) response = DRAW_PIXEL_TYPES;
			return kQANoErr;
		case kQAGestalt_TexturePixelTypesAllowed:
		case kQAGestalt_TexturePixelTypesPreferred:
			*(unsigned long *) response = DRAW_PIXEL_TYPES;
			return kQANoErr;
		case kQAGestalt_BitmapPixelTypesAllowed:
		case kQAGestalt_BitmapPixelTypesPreferred:
			*(unsigned long *) response = DRAW_PIXEL_TYPES;
			return kQANoErr;
		case kQAGestalt_OptionalFeatures2:
			*(unsigned long *) response = kQAOptional2_Busy | kQAOptional2_SwapBuffers | kQAOptional2_Chromakey |
				kQAOptional2_FlipOrigin | kQAOptional2_BitmapScale | kQAOptional2_DrawContextScale;
			return kQANoErr;
		case kQAGestalt_MultiTextureMax:
			*(long *) response = 0;
			return kQANoErr;
		default:
			return kQAGestaltUnknown;
	}
}

static int engine_matches(long vendorID, long engineID)
{
	return (vendorID == kQAVendor_BestChoice || vendorID == opengl_engine.vendor) &&
		(vendorID == kQAVendor_BestChoice || engineID == opengl_engine.engine);
}

TQAError QAEngineEnable(long vendorID, long engineID)
{
	if (!engine_matches(vendorID, engineID))
		return kQAParamErr;
	opengl_engine.enabled = 1;
	return kQANoErr;
}

TQAError QAEngineDisable(long vendorID, long engineID)
{
	if (!engine_matches(vendorID, engineID))
		return kQAParamErr;
	opengl_engine.enabled = 0;
	return kQANoErr;
}

/* ---- Draw contexts ---------------------------------------------------------------------------------------- */

TQAError QADrawContextNew(const TQADevice *device, const TQARect *rect, const TQAClip *clip, const TQAEngine *engine,
	unsigned long flags, TQADrawContext **newDrawContext)
{
	struct rave_context *c;
	TQAError error;
	TQARect limits, destination;

	if (newDrawContext == NULL)
		return kQAParamErr;
	*newDrawContext = NULL;
	if (device == NULL || rect == NULL || engine != &opengl_engine)
		return kQAParamErr;
	error = QAEngineCheckDevice(engine, device);
	if (error != kQANoErr)
		return error;
	/* the clip must be NULL for a memory device (QADrawContextNew); a GDevice's may be a region */
	if (clip != NULL && device->deviceType == kQADeviceMemory)
		return kQAParamErr;
	/* The engine does not do draw context caches (QADrawContextNew: an engine that cannot do caching refuses the flag) */
	if (flags & kQAContext_Cache)
		return kQANotSupported;
	/* The area of the device the context may use: a memory device is 0..width by 0..height, a screen the bounds of its
	   pixel map in global coordinates */
	if (device->deviceType == kQADeviceMemory) {
		limits.left = 0; limits.top = 0;
		limits.right = device->device.memoryDevice.width;
		limits.bottom = device->device.memoryDevice.height;
	} else {
		struct rave_screen screen;

		if (rave_screen_describe(device->device.gDevice, &screen) != kQANoErr)
			return kQANotSupported;
		limits = screen.bounds;
	}
	/* kQAContext_Scale: `rect` points to two rectangles, the size the frame is rendered at and the area of the device it
	   is shown in (the frame is scaled to it) */
	destination = *rect;
	if (flags & kQAContext_Scale) {
		destination = rect[1];
		if (destination.right <= destination.left || destination.bottom <= destination.top)
			return kQAParamErr;
	}
	if (rect->right <= rect->left || rect->bottom <= rect->top || destination.left < limits.left ||
		destination.top < limits.top || destination.right > limits.right || destination.bottom > limits.bottom)
		return kQAParamErr;
	if (!(flags & kQAContext_Scale) && (rect->left < limits.left || rect->top < limits.top || rect->right > limits.right ||
		rect->bottom > limits.bottom))
		return kQAParamErr;

	c = calloc(1, sizeof *c);
	if (c == NULL)
		return kQAOutOfMemory;
	c->device = *device;
	c->rect = *rect;
	c->dest = destination;
	c->scaled = (flags & kQAContext_Scale) != 0;
	if (clip != NULL)
		c->clip = *clip;
	c->flags = flags;
	c->width = rect->right - rect->left;
	c->height = rect->bottom - rect->top;
	c->has_depth = !(flags & kQAContext_NoZBuffer);
	c->buffer = calloc((size_t) c->width * (size_t) c->height, 4);
	if (c->buffer == NULL) {
		free(c);
		return kQAOutOfMemory;
	}
	c->pub.drawPrivate = (TQADrawPrivate *) c;
	c->pub.version = kQAVersion_1_6;
	rave_context_init_methods(c);
	rave_state_defaults(c);
	error = rave_gl_create(c);
	if (error != kQANoErr) {
		free(c->buffer);
		free(c);
		return error;
	}
	*newDrawContext = &c->pub;
	return kQANoErr;
}

void QADrawContextDelete(TQADrawContext *drawContext)
{
	struct rave_context *c = (struct rave_context *) drawContext;

	if (c == NULL)
		return;
	rave_gl_destroy(c);
	free(c->submitted);
	free(c->submitted_texture);
	free(c->buffer);
	free(c);
}

/* ---- Textures ------------------------------------------------------------------------------------------------ */
/* ---- Bitmaps and color tables (color tables are not supported yet: there are no CL4 and CL8 images) ------------ */

TQAError QAColorTableNew(const TQAEngine *engine, TQAColorTableType tableType, void *pixelData,
	long transparentIndexFlag, TQAColorTable **newTable)
{
	(void) engine; (void) tableType; (void) pixelData; (void) transparentIndexFlag;
	if (newTable != NULL)
		*newTable = NULL;
	return kQANotSupported;
}

void QAColorTableDelete(const TQAEngine *engine, TQAColorTable *colorTable)
{
	(void) engine; (void) colorTable;
}

TQAError QATextureNew(const TQAEngine *engine, unsigned long flags, TQAImagePixelType pixelType,
	const TQAImage images[], TQATexture **newTexture)
{
	if (newTexture != NULL)
		*newTexture = NULL;
	if (engine != &opengl_engine)
		return kQAParamErr;
	return rave_texture_new(flags, pixelType, images, newTexture);
}

/* The engine keeps its own copy of the image, so a texture is detached from the program's memory from the start */
TQAError QATextureDetach(const TQAEngine *engine, TQATexture *texture)
{
	return (engine == &opengl_engine && texture != NULL) ? kQANoErr : kQAParamErr;
}

void QATextureDelete(const TQAEngine *engine, TQATexture *texture)
{
	if (engine == &opengl_engine)
		rave_texture_free(texture);
}

/* Color lookup tables are not offered, so no texture has one to bind */
TQAError QATextureBindColorTable(const TQAEngine *engine, TQATexture *texture, TQAColorTable *colorTable)
{
	(void) engine; (void) texture; (void) colorTable;
	return kQANotSupported;
}

TQAError QABitmapNew(const TQAEngine *engine, unsigned long flags, TQAImagePixelType pixelType,
	const TQAImage *image, TQABitmap **newBitmap)
{
	if (newBitmap != NULL)
		*newBitmap = NULL;
	if (engine != &opengl_engine)
		return kQAParamErr;
	return rave_bitmap_new(flags, pixelType, image, newBitmap);
}

/* The engine keeps its own copy of the image, like the textures' */
TQAError QABitmapDetach(const TQAEngine *engine, TQABitmap *bitmap)
{
	return (engine == &opengl_engine && bitmap != NULL) ? kQANoErr : kQAParamErr;
}

void QABitmapDelete(const TQAEngine *engine, TQABitmap *bitmap)
{
	if (engine == &opengl_engine)
		rave_bitmap_free(bitmap);
}

TQAError QABitmapBindColorTable(const TQAEngine *engine, TQABitmap *bitmap, TQAColorTable *colorTable)
{
	(void) engine; (void) bitmap; (void) colorTable;
	return kQANotSupported;
}

TQAError QAAccessTexture(const TQAEngine *engine, TQATexture *texture, long mipmapLevel, long flags,
	TQAPixelBuffer *buffer)
{
	(void) engine; (void) texture; (void) mipmapLevel; (void) flags; (void) buffer;
	return kQANotSupported;
}

TQAError QAAccessTextureEnd(const TQAEngine *engine, TQATexture *texture, const TQARect *dirtyRect)
{
	(void) engine; (void) texture; (void) dirtyRect;
	return kQANotSupported;
}

TQAError QAAccessBitmap(const TQAEngine *engine, TQABitmap *bitmap, long flags, TQAPixelBuffer *buffer)
{
	(void) engine; (void) bitmap; (void) flags; (void) buffer;
	return kQANotSupported;
}

TQAError QAAccessBitmapEnd(const TQAEngine *engine, TQABitmap *bitmap, const TQARect *dirtyRect)
{
	(void) engine; (void) bitmap; (void) dirtyRect;
	return kQANotSupported;
}
