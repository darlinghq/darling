/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-only */
/* The software engine of QuickDraw 3D RAVE on OpenGL: what the engine and its draw contexts keep.
 *
 * A draw context renders with its own offscreen CGL context into a buffer of the engine's (CGLSetOffScreen:
 * 32-bit pixels, the bytes alpha, red, green and blue, the first row at the top), and presents the buffer into
 * the device's memory at the end of a frame, in the pixel format of the device. All of it runs on the thread
 * that makes the RAVE call: the engine starts no thread, and it makes its CGL context current only inside a
 * call, restoring the caller's current context before it returns. */
#ifndef RAVE_PRIVATE_H
#define RAVE_PRIVATE_H

#include "RAVE.h"

#include <OpenGL/OpenGL.h>

/* The size of the tables of state variables (tags are below 160 for all the tags that are stored) */
#define RAVE_TAGS 160

/* A texture: the images the program gave, converted to 8 bit RGBA, top row first, one per level */
#define RAVE_MAX_LEVELS 12
struct TQATexture {
	unsigned long serial;               /* never reused: a context's GL texture is looked up by it */
	unsigned long flags;
	int levels;
	long width[RAVE_MAX_LEVELS], height[RAVE_MAX_LEVELS];
	unsigned char *rgba[RAVE_MAX_LEVELS];
};

/* The GL textures of a draw context's CGL context, made from the engine's textures when they are first drawn with */
#define RAVE_GL_TEXTURES 8
struct rave_gl_texture {
	unsigned long serial;               /* 0: free */
	unsigned int name;                  /* the GL texture */
	unsigned long used;
};

/* A bitmap (QABitmapNew): an image of 8 bit RGBA drawn at a vertex; it shares the representation, and the GL texture
   cache, of the textures */
struct TQABitmap {
	struct TQATexture image;
};

struct rave_context {
	TQADrawContext pub;                 /* first: the program's pointer is the context's */
	TQADevice device;                   /* a copy of what the program gave */
	TQARect rect;                       /* the part of the device the context draws into */
	TQARect dest;                       /* where the finished frame goes: rect, or the second rectangle of a scaled context */
	int scaled;                         /* kQAContext_Scale: the frame is rendered at the size of rect and scaled to dest */
	TQAClip clip;                       /* the clip of a GDevice context (clip.clip.clipRgn is NULL: no clip) */
	unsigned long flags;
	long width, height;
	unsigned char *buffer;              /* the pixels the CGL context renders into: width * height * 4 */
	CGLContextObj gl;
	int rendering;                      /* between RenderStart and RenderEnd */
	int has_depth;
	unsigned long int_state[RAVE_TAGS];
	float float_state[RAVE_TAGS];
	const void *ptr_state[2];           /* kQATag_Texture, kQATag_MultiTexture */
	TQAVGouraud *submitted;             /* the vertices of QASubmitVerticesGouraud, copied */
	unsigned long submitted_count;
	TQAVTexture *submitted_texture;     /* the vertices of QASubmitVerticesTexture, copied */
	unsigned long submitted_texture_count;
	struct rave_gl_texture gl_textures[RAVE_GL_TEXTURES];
	unsigned long gl_texture_clock;
	unsigned int chroma_name;           /* the GL texture of a chroma keyed draw */
	TQANoticeMethod notice[kQAMethod_NumSelectors];
	void *notice_refcon[kQAMethod_NumSelectors];
};

/* rave_methods.c: the methods of TQADrawContext, the state variables and the method table */
void rave_context_init_methods(struct rave_context *c);
void rave_state_defaults(struct rave_context *c);

/* rave_render.c: OpenGL */
TQAError rave_gl_create(struct rave_context *c);
void rave_gl_destroy(struct rave_context *c);
/* Makes the context's CGL context current and returns the one that was; rave_gl_leave restores it */
CGLContextObj rave_gl_enter(struct rave_context *c);
void rave_gl_leave(CGLContextObj previous);
void rave_gl_apply_tag(struct rave_context *c, int tag);
void rave_render_start(struct rave_context *c, const TQARect *dirty);
void rave_render_finish(struct rave_context *c, int wait);
void rave_draw_vertices(struct rave_context *c, TQAVertexMode mode, const TQAVGouraud *vertices, unsigned long count);
void rave_draw_mesh(struct rave_context *c, unsigned long triangles, const TQAIndexedTriangle *mesh);
void rave_draw_texture_vertices(struct rave_context *c, TQAVertexMode mode, const TQAVTexture *vertices,
	unsigned long count);
void rave_draw_texture_mesh(struct rave_context *c, unsigned long triangles, const TQAIndexedTriangle *mesh);
void rave_draw_bitmap(struct rave_context *c, const TQAVGouraud *v, const TQABitmap *bitmap);
/* The frame's start: continues from the pixels in the render buffer (after the program's image buffer initialize method) */
void rave_upload_buffer(struct rave_context *c);

/* rave_texture.c: the textures of the engine (TQATexture is struct TQATexture above) */
TQAError rave_texture_new(unsigned long flags, TQAImagePixelType pixelType, const TQAImage images[],
	TQATexture **newTexture);
void rave_texture_free(TQATexture *texture);

/* rave_texture.c: bitmaps */
void rave_bitmap_free(TQABitmap *bitmap);
TQAError rave_bitmap_new(unsigned long flags, TQAImagePixelType pixelType, const TQAImage *image, TQABitmap **newBitmap);

/* rave_gdevice.c: a Mac OS graphics device (GDHandle) as a place to draw into. The routines read the documented layout
   of the GDevice and PixMap records (Imaging With QuickDraw) and ask QuickDraw about regions; they are the only code of the
   engine that knows of the Toolbox. */
struct rave_screen {
	unsigned char *base;                /* the pixel of (left, top) of bounds */
	long rowBytes;
	TQAImagePixelType type;             /* kQAPixel_RGB16 or kQAPixel_RGB32 */
	TQARect bounds;                     /* the part of the global coordinate plane the memory covers */
};
TQAError rave_screen_describe(void **gdevice, struct rave_screen *screen);
/* Whether the global point (x, y) is inside the clip region of the device (a clip with no region: always) */
int rave_clip_is_rect(const TQAClip *clip);
void rave_clip_bounds(const TQAClip *clip, TQARect *bounds);
int rave_clip_contains(const TQAClip *clip, long x, long y);

/* rave_notice.c: the notice methods of a draw context, which are procedure pointers of the program */
void rave_notice_call_standard(struct rave_context *c, TQAMethodSelector method);
/* ImageBufferInitialize and ImageBuffer2DComposite: the buffer is given to the program in the pixel format of the device */
int rave_notice_call_buffer(struct rave_context *c, TQAMethodSelector method, const TQARect *dirty);

/* rave_present.c: the end of a frame */
TQAError rave_present(struct rave_context *c, const TQARect *modified);
/* The pixel type the device takes frames in (the memory device's, or that of the screen of a GDevice) */
TQAImagePixelType rave_device_pixel_type(const struct rave_context *c);
/* Converts the render buffer's pixels to and from a buffer in a device pixel type (rows of width * bytes, no padding) */
void rave_pixels_to_device(const struct rave_context *c, TQAImagePixelType type, unsigned char *dest);
void rave_pixels_from_device(struct rave_context *c, TQAImagePixelType type, const unsigned char *source);

#endif
