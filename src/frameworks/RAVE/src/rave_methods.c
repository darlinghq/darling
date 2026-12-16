/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-only */
/* The methods of a TQADrawContext. A program calls them through the QA* macros of RAVE.h, which load a pointer from
   the context and call it. A program of the classic Mac OS (a PEF fragment) takes that pointer for the address of
   a transition vector, the pair {code, TOC} of a routine of Mac OS Runtime Architectures (chapter 2), and calls the
   code in the first word. So the table of a draw context holds addresses of such pairs, not the addresses of the
   routines. The TOC of a routine of this library is unused: it is Mach-O code, which does not use r2.

   Sources: "Inside Macintosh: QuickDraw 3D RAVE", "Draw Context Structure", "Public Draw Context Methods", "Tags for
   State Variables" and the descriptions of the state variables. */
#include "rave_private.h"

#include <stdlib.h>
#include <string.h>

struct transition_vector {
	void *code;
	void *toc;
};

#define VECTOR(name) static const struct transition_vector name##_vector = { (void *) name, NULL }
#define METHOD(name) (void *) &name##_vector

static struct rave_context *ctx(const TQADrawContext *c)
{
	return (struct rave_context *) c;
}

/* ---- State ---------------------------------------------------------------------------------------------- */

static int valid_tag(int tag)
{
	return tag >= 0 && tag < RAVE_TAGS;
}

static float clamp01(float v)
{
	return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
}

void rave_state_defaults(struct rave_context *c)
{
	memset(c->int_state, 0, sizeof c->int_state);
	memset(c->float_state, 0, sizeof c->float_state);
	/* the default of kQATag_ZFunction is LT for a z-buffered context and None otherwise, that of kQATag_Blend
	   PreMultiply, of the background color 0.0 (every channel), and of the width 1.0 */
	c->int_state[kQATag_ZFunction] = c->has_depth ? kQAZFunction_LT : kQAZFunction_None;
	c->int_state[kQATag_Blend] = kQABlend_PreMultiply;
	c->int_state[kQATag_ChannelMask] = kQAChannelMask_r | kQAChannelMask_g | kQAChannelMask_b | kQAChannelMask_a;
	c->int_state[kQATag_ZBufferMask] = kQAZBufferMask_Enable;
	c->float_state[kQATag_Width] = 1.0f;
	c->float_state[kQATag_ZMinScale] = 1.0f;
	c->float_state[kQATag_BitmapScale_x] = 1.0f;
	c->float_state[kQATag_BitmapScale_y] = 1.0f;
}

static void set_float(TQADrawContext *drawContext, TQATagFloat tag, float newValue)
{
	struct rave_context *c = ctx(drawContext);

	if (!valid_tag(tag) || tag == kQATag_ZMinOffset || tag == kQATag_ZMinScale)
		return;
	switch (tag) {
		case kQATag_ColorBG_a:
		case kQATag_ColorBG_r:
		case kQATag_ColorBG_g:
		case kQATag_ColorBG_b:
			newValue = clamp01(newValue);
			break;
		case kQATag_Width:
			newValue = newValue < 0.0f ? 0.0f : newValue > (float) kQAMaxWidth ? (float) kQAMaxWidth : newValue;
			break;
		default:
			break;
	}
	c->float_state[tag] = newValue;
	rave_gl_apply_tag(c, tag);
}

static void set_int(TQADrawContext *drawContext, TQATagInt tag, unsigned long newValue)
{
	struct rave_context *c = ctx(drawContext);

	if (!valid_tag(tag))
		return;
	/* a context with no z buffer has only the function None */
	if (tag == kQATag_ZFunction && (!c->has_depth || newValue > kQAZFunction_False))
		return;
	if (tag == kQATag_Blend && newValue > kQABlend_Interpolate)
		return;
	c->int_state[tag] = newValue;
	rave_gl_apply_tag(c, tag);
}

static void set_ptr(TQADrawContext *drawContext, TQATagPtr tag, const void *newValue)
{
	struct rave_context *c = ctx(drawContext);

	if (tag == kQATag_Texture)
		c->ptr_state[0] = newValue;
	else if (tag == kQATag_MultiTexture)
		c->ptr_state[1] = newValue;
}

static float get_float(const TQADrawContext *drawContext, TQATagFloat tag)
{
	return valid_tag(tag) ? ctx(drawContext)->float_state[tag] : 0.0f;
}

static unsigned long get_int(const TQADrawContext *drawContext, TQATagInt tag)
{
	return valid_tag(tag) ? ctx(drawContext)->int_state[tag] : 0;
}

static void *get_ptr(const TQADrawContext *drawContext, TQATagPtr tag)
{
	const struct rave_context *c = ctx(drawContext);

	if (tag == kQATag_Texture)
		return (void *) c->ptr_state[0];
	if (tag == kQATag_MultiTexture)
		return (void *) c->ptr_state[1];
	return NULL;
}

/* ---- Drawing ---------------------------------------------------------------------------------------------- */

static void draw_point(const TQADrawContext *drawContext, const TQAVGouraud *v)
{
	if (v != NULL)
		rave_draw_vertices(ctx(drawContext), kQAVertexMode_Point, v, 1);
}

static void draw_line(const TQADrawContext *drawContext, const TQAVGouraud *v0, const TQAVGouraud *v1)
{
	TQAVGouraud pair[2];

	if (v0 == NULL || v1 == NULL)
		return;
	pair[0] = *v0;
	pair[1] = *v1;
	rave_draw_vertices(ctx(drawContext), kQAVertexMode_Line, pair, 2);
}

static void draw_tri_gouraud(const TQADrawContext *drawContext, const TQAVGouraud *v0, const TQAVGouraud *v1,
	const TQAVGouraud *v2, unsigned long flags)
{
	TQAVGouraud tri[3];

	(void) flags;
	if (v0 == NULL || v1 == NULL || v2 == NULL)
		return;
	tri[0] = *v0;
	tri[1] = *v1;
	tri[2] = *v2;
	rave_draw_vertices(ctx(drawContext), kQAVertexMode_Tri, tri, 3);
}

static void draw_v_gouraud(const TQADrawContext *drawContext, unsigned long nVertices, TQAVertexMode vertexMode,
	const TQAVGouraud vertices[], const unsigned long flags[])
{
	(void) flags;
	if (vertices != NULL && (unsigned long) vertexMode < kQAVertexMode_NumModes)
		rave_draw_vertices(ctx(drawContext), vertexMode, vertices, nVertices);
}

static void submit_vertices_gouraud(const TQADrawContext *drawContext, unsigned long nVertices,
	const TQAVGouraud *vertices)
{
	struct rave_context *c = ctx(drawContext);
	TQAVGouraud *copy;

	free(c->submitted);
	c->submitted = NULL;
	c->submitted_count = 0;
	if (vertices == NULL || nVertices == 0)
		return;
	copy = malloc(nVertices * sizeof *copy);
	if (copy == NULL)
		return;
	memcpy(copy, vertices, nVertices * sizeof *copy);
	c->submitted = copy;
	c->submitted_count = nVertices;
}

static void draw_tri_mesh_gouraud(const TQADrawContext *drawContext, unsigned long nTriangles,
	const TQAIndexedTriangle *triangles)
{
	if (triangles != NULL)
		rave_draw_mesh(ctx(drawContext), nTriangles, triangles);
}

static void draw_tri_texture(const TQADrawContext *drawContext, const TQAVTexture *v0, const TQAVTexture *v1,
	const TQAVTexture *v2, unsigned long flags)
{
	TQAVTexture tri[3];

	(void) flags;
	if (v0 == NULL || v1 == NULL || v2 == NULL)
		return;
	tri[0] = *v0;
	tri[1] = *v1;
	tri[2] = *v2;
	rave_draw_texture_vertices(ctx(drawContext), kQAVertexMode_Tri, tri, 3);
}

static void draw_v_texture(const TQADrawContext *drawContext, unsigned long nVertices, TQAVertexMode vertexMode,
	const TQAVTexture vertices[], const unsigned long flags[])
{
	(void) flags;
	if (vertices != NULL && (unsigned long) vertexMode < kQAVertexMode_NumModes)
		rave_draw_texture_vertices(ctx(drawContext), vertexMode, vertices, nVertices);
}

static void draw_bitmap(const TQADrawContext *drawContext, const TQAVGouraud *v, TQABitmap *bitmap)
{
	if (v != NULL && bitmap != NULL)
		rave_draw_bitmap(ctx(drawContext), v, bitmap);
}

static void submit_vertices_texture(const TQADrawContext *drawContext, unsigned long nVertices,
	const TQAVTexture *vertices)
{
	struct rave_context *c = ctx(drawContext);
	TQAVTexture *copy;

	free(c->submitted_texture);
	c->submitted_texture = NULL;
	c->submitted_texture_count = 0;
	if (vertices == NULL || nVertices == 0)
		return;
	copy = malloc(nVertices * sizeof *copy);
	if (copy == NULL)
		return;
	memcpy(copy, vertices, nVertices * sizeof *copy);
	c->submitted_texture = copy;
	c->submitted_texture_count = nVertices;
}

static void draw_tri_mesh_texture(const TQADrawContext *drawContext, unsigned long nTriangles,
	const TQAIndexedTriangle *triangles)
{
	if (triangles != NULL)
		rave_draw_texture_mesh(ctx(drawContext), nTriangles, triangles);
}

static void submit_multi_texture_params(const TQADrawContext *drawContext, unsigned long nParams,
	const TQAVMultiTexture *params)
{
	(void) drawContext; (void) nParams; (void) params;
}

/* ---- Frames ---------------------------------------------------------------------------------------------- */

static void render_start(const TQADrawContext *drawContext, const TQARect *dirtyRect,
	const TQADrawContext *initialContext)
{
	/* the engine has no draw context caches (QADrawContextNew refuses the flag), so there is no initial context */
	(void) initialContext;
	rave_render_start(ctx(drawContext), dirtyRect);
}

/* The frame is complete in the render buffer: the program's 2D composite method adds its own drawing, and the frame is
   written into the device */
static TQAError show_frame(struct rave_context *c, const TQARect *modifiedRect)
{
	/* what the program draws can be anywhere in the buffer, so the whole of it is written when the method is set */
	if (rave_notice_call_buffer(c, kQAMethod_ImageBuffer2DComposite, modifiedRect))
		modifiedRect = NULL;
	return rave_present(c, modifiedRect);
}

static TQAError render_end(const TQADrawContext *drawContext, const TQARect *modifiedRect)
{
	struct rave_context *c = ctx(drawContext);
	TQAError error = kQANoErr;

	if (!c->rendering)
		return kQAError;
	rave_render_finish(c, 1);
	c->rendering = 0;
	/* kQATag_DontSwap: the frame is presented by QASwapBuffers instead */
	if (!c->int_state[kQATag_DontSwap])
		error = show_frame(c, modifiedRect);
	rave_notice_call_standard(c, kQAMethod_RenderCompletion);
	return error;
}

static TQAError render_abort(const TQADrawContext *drawContext)
{
	struct rave_context *c = ctx(drawContext);

	if (c->rendering) {
		rave_render_finish(c, 1);
		c->rendering = 0;
	}
	return kQANoErr;
}

static TQAError flush(const TQADrawContext *drawContext)
{
	if (ctx(drawContext)->rendering)
		rave_render_finish(ctx(drawContext), 0);
	return kQANoErr;
}

static TQAError sync_method(const TQADrawContext *drawContext)
{
	if (ctx(drawContext)->rendering)
		rave_render_finish(ctx(drawContext), 1);
	return kQANoErr;
}

static TQABoolean busy(const TQADrawContext *drawContext)
{
	(void) drawContext;
	return 0;
}

static TQAError swap_buffers(const TQADrawContext *drawContext, const TQARect *dirtyRect)
{
	return show_frame(ctx(drawContext), dirtyRect);
}

static TQAError set_notice_method(const TQADrawContext *drawContext, TQAMethodSelector method,
	TQANoticeMethod completionCallBack, void *refCon)
{
	struct rave_context *c = ctx(drawContext);

	if ((unsigned long) method >= kQAMethod_NumSelectors)
		return kQAParamErr;
	c->notice[method] = completionCallBack;
	c->notice_refcon[method] = refCon;
	return kQANoErr;
}

static TQAError get_notice_method(const TQADrawContext *drawContext, TQAMethodSelector method,
	TQANoticeMethod *completionCallBack, void **refCon)
{
	const struct rave_context *c = ctx(drawContext);

	if ((unsigned long) method >= kQAMethod_NumSelectors || completionCallBack == NULL || refCon == NULL)
		return kQAParamErr;
	*completionCallBack = c->notice[method];
	*refCon = c->notice_refcon[method];
	return kQANoErr;
}

/* The buffers cannot be reached by the program, and the engine does not say it offers that (kQAOptional_Access...) */
static TQAError access_draw_buffer(const TQADrawContext *drawContext, TQAPixelBuffer *buffer)
{
	(void) drawContext; (void) buffer;
	return kQANotSupported;
}

static TQAError access_draw_buffer_end(const TQADrawContext *drawContext, const TQARect *dirtyRect)
{
	(void) drawContext; (void) dirtyRect;
	return kQANotSupported;
}

static TQAError access_z_buffer(const TQADrawContext *drawContext, TQAZBuffer *buffer)
{
	(void) drawContext; (void) buffer;
	return kQANotSupported;
}

static TQAError access_z_buffer_end(const TQADrawContext *drawContext, const TQARect *dirtyRect)
{
	(void) drawContext; (void) dirtyRect;
	return kQANotSupported;
}

static TQAError clear_draw_buffer(const TQADrawContext *drawContext, const TQARect *rect,
	const TQADrawContext *initialContext)
{
	(void) drawContext; (void) rect; (void) initialContext;
	return kQANotSupported;
}

static TQAError clear_z_buffer(const TQADrawContext *drawContext, const TQARect *rect,
	const TQADrawContext *initialContext)
{
	(void) drawContext; (void) rect; (void) initialContext;
	return kQANotSupported;
}

static TQAError texture_from_context(const TQADrawContext *drawContext, unsigned long flags, TQATexture **newTexture)
{
	(void) drawContext; (void) flags;
	if (newTexture != NULL)
		*newTexture = NULL;
	return kQANotSupported;
}

static TQAError bitmap_from_context(const TQADrawContext *drawContext, unsigned long flags, TQABitmap **newBitmap)
{
	(void) drawContext; (void) flags;
	if (newBitmap != NULL)
		*newBitmap = NULL;
	return kQANotSupported;
}

VECTOR(set_float); VECTOR(set_int); VECTOR(set_ptr); VECTOR(get_float); VECTOR(get_int); VECTOR(get_ptr);
VECTOR(draw_point); VECTOR(draw_line); VECTOR(draw_tri_gouraud); VECTOR(draw_tri_texture);
VECTOR(draw_v_gouraud); VECTOR(draw_v_texture); VECTOR(draw_bitmap); VECTOR(render_start); VECTOR(render_end);
VECTOR(render_abort); VECTOR(flush); VECTOR(sync_method); VECTOR(submit_vertices_gouraud);
VECTOR(submit_vertices_texture); VECTOR(draw_tri_mesh_gouraud); VECTOR(draw_tri_mesh_texture);
VECTOR(set_notice_method); VECTOR(get_notice_method); VECTOR(submit_multi_texture_params);
VECTOR(access_draw_buffer); VECTOR(access_draw_buffer_end); VECTOR(access_z_buffer); VECTOR(access_z_buffer_end);
VECTOR(clear_draw_buffer); VECTOR(clear_z_buffer); VECTOR(texture_from_context); VECTOR(bitmap_from_context);
VECTOR(busy); VECTOR(swap_buffers);

void rave_context_init_methods(struct rave_context *c)
{
	TQADrawContext *p = &c->pub;

	p->setFloat = METHOD(set_float);
	p->setInt = METHOD(set_int);
	p->setPtr = METHOD(set_ptr);
	p->getFloat = METHOD(get_float);
	p->getInt = METHOD(get_int);
	p->getPtr = METHOD(get_ptr);
	p->drawPoint = METHOD(draw_point);
	p->drawLine = METHOD(draw_line);
	p->drawTriGouraud = METHOD(draw_tri_gouraud);
	p->drawTriTexture = METHOD(draw_tri_texture);
	p->drawVGouraud = METHOD(draw_v_gouraud);
	p->drawVTexture = METHOD(draw_v_texture);
	p->drawBitmap = METHOD(draw_bitmap);
	p->renderStart = METHOD(render_start);
	p->renderEnd = METHOD(render_end);
	p->renderAbort = METHOD(render_abort);
	p->flush = METHOD(flush);
	p->sync = METHOD(sync_method);
	p->submitVerticesGouraud = METHOD(submit_vertices_gouraud);
	p->submitVerticesTexture = METHOD(submit_vertices_texture);
	p->drawTriMeshGouraud = METHOD(draw_tri_mesh_gouraud);
	p->drawTriMeshTexture = METHOD(draw_tri_mesh_texture);
	p->setNoticeMethod = METHOD(set_notice_method);
	p->getNoticeMethod = METHOD(get_notice_method);
	p->submitMultiTextureParams = METHOD(submit_multi_texture_params);
	p->accessDrawBuffer = METHOD(access_draw_buffer);
	p->accessDrawBufferEnd = METHOD(access_draw_buffer_end);
	p->accessZBuffer = METHOD(access_z_buffer);
	p->accessZBufferEnd = METHOD(access_z_buffer_end);
	p->clearDrawBuffer = METHOD(clear_draw_buffer);
	p->clearZBuffer = METHOD(clear_z_buffer);
	p->textureFromContext = METHOD(texture_from_context);
	p->bitmapFromContext = METHOD(bitmap_from_context);
	p->busy = METHOD(busy);
	p->swapBuffers = METHOD(swap_buffers);
}
