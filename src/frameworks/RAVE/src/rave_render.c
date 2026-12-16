/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-only */
/* The OpenGL half of the engine: a draw context renders into its own offscreen CGL context.

   The coordinates of a RAVE vertex are in pixels from the upper left corner of the draw context, with z from 0.0
   (near) to 1.0 (far) ("Vertex Structures": x and y relative to the upper left corner of the draw context
   rectangle, lower z values closer to the origin). The projection maps them straight to the window: x and y to
   the viewport with the y axis down, z to the depth range, so a z of 0.25 gives the depth 0.25 whatever the
   viewport. An alpha of 1.0 is opaque ("Vertex Structures": a). The blending functions are those of "Blending
   Operations": kQABlend_PreMultiply keeps the source color as it is, kQABlend_Interpolate scales it by the source
   alpha, and the destination always keeps 1 - the source alpha; the alpha channel is
   a = 1 - (1 - as)(1 - ad) in both, which is as + ad (1 - as).

   The state variables are read when a frame starts and when one changes during a frame. */
#include "rave_private.h"

#define GL_GLEXT_PROTOTYPES 1
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>

CGLContextObj rave_gl_enter(struct rave_context *c)
{
	CGLContextObj previous = CGLGetCurrentContext();

	CGLSetCurrentContext(c->gl);
	return previous;
}

void rave_gl_leave(CGLContextObj previous)
{
	CGLSetCurrentContext(previous);
}

TQAError rave_gl_create(struct rave_context *c)
{
	CGLPixelFormatAttribute attributes[10];
	CGLPixelFormatObj format = NULL;
	GLint screens = 0;
	int n = 0;

	attributes[n++] = kCGLPFAOffScreen;
	attributes[n++] = kCGLPFAColorSize;
	attributes[n++] = (CGLPixelFormatAttribute) 32;
	attributes[n++] = kCGLPFAAlphaSize;
	attributes[n++] = (CGLPixelFormatAttribute) 8;
	if (c->has_depth) {
		attributes[n++] = kCGLPFADepthSize;
		attributes[n++] = (CGLPixelFormatAttribute) ((c->flags & kQAContext_DeepZ) ? 24 : 16);
	}
	attributes[n] = (CGLPixelFormatAttribute) 0;
	if (CGLChoosePixelFormat(attributes, &format, &screens) != kCGLNoError || format == NULL)
		return kQAError;
	if (CGLCreateContext(format, NULL, &c->gl) != kCGLNoError || c->gl == NULL) {
		CGLDestroyPixelFormat(format);
		return kQAError;
	}
	CGLDestroyPixelFormat(format);
	if (CGLSetOffScreen(c->gl, (GLsizei) c->width, (GLsizei) c->height, (GLint) (c->width * 4), c->buffer) !=
		kCGLNoError) {
		CGLDestroyContext(c->gl);
		c->gl = NULL;
		return kQAError;
	}
	return kQANoErr;
}

void rave_gl_destroy(struct rave_context *c)
{
	if (c->gl != NULL) {
		if (CGLGetCurrentContext() == c->gl)
			CGLSetCurrentContext(NULL);
		CGLDestroyContext(c->gl);
		c->gl = NULL;
	}
}

static GLenum depth_func(unsigned long z)
{
	switch (z) {
		case kQAZFunction_LT: return GL_LESS;
		case kQAZFunction_EQ: return GL_EQUAL;
		case kQAZFunction_LE: return GL_LEQUAL;
		case kQAZFunction_GT: return GL_GREATER;
		case kQAZFunction_NE: return GL_NOTEQUAL;
		case kQAZFunction_GE: return GL_GEQUAL;
		case kQAZFunction_False: return GL_NEVER;
		default: return GL_ALWAYS;
	}
}

/* Sets the OpenGL state from the state variables; the context is current */
static void apply_state(struct rave_context *c)
{
	unsigned long mask = c->int_state[kQATag_ChannelMask];
	float width = c->float_state[kQATag_Width];

	if (c->has_depth && c->int_state[kQATag_ZFunction] != kQAZFunction_None) {
		glEnable(GL_DEPTH_TEST);
		glDepthFunc(depth_func(c->int_state[kQATag_ZFunction]));
		glDepthMask(c->int_state[kQATag_ZBufferMask] ? GL_TRUE : GL_FALSE);
	} else {
		glDisable(GL_DEPTH_TEST);
		glDepthMask(GL_FALSE);
	}
	glColorMask((mask & kQAChannelMask_r) != 0, (mask & kQAChannelMask_g) != 0, (mask & kQAChannelMask_b) != 0,
		(mask & kQAChannelMask_a) != 0);
	glEnable(GL_BLEND);
	if (c->int_state[kQATag_Blend] == kQABlend_Interpolate)
		glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
	else
		glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
	glPointSize(width > 0.0f ? width : 1.0f);
	glLineWidth(width > 0.0f ? width : 1.0f);
}

void rave_gl_apply_tag(struct rave_context *c, int tag)
{
	CGLContextObj previous;

	(void) tag;
	if (!c->rendering)
		return;
	previous = rave_gl_enter(c);
	apply_state(c);
	rave_gl_leave(previous);
}

void rave_render_start(struct rave_context *c, const TQARect *dirty)
{
	CGLContextObj previous;
	/* the projection: x' = 2x/w - 1, y' = 1 - 2y/h, z' = 2z - 1, which the depth range maps back to z */
	GLfloat projection[16] = { 0 };

	if (c->rendering)
		return;
	previous = rave_gl_enter(c);
	projection[0] = 2.0f / (GLfloat) c->width;
	projection[5] = -2.0f / (GLfloat) c->height;
	projection[10] = 2.0f;
	projection[12] = -1.0f;
	projection[13] = 1.0f;
	projection[14] = -1.0f;
	projection[15] = 1.0f;
	glViewport(0, 0, (GLsizei) c->width, (GLsizei) c->height);
	glMatrixMode(GL_PROJECTION);
	glLoadMatrixf(projection);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	glDisable(GL_CULL_FACE);
	glDisable(GL_LIGHTING);
	glDisable(GL_TEXTURE_2D);
	glDepthRange(0.0, 1.0);

	/* the frame starts from the background color (the engine has no draw context cache to start from); only
	   the dirty rectangle of the draw context is cleared when the program gives one */
	glDisable(GL_BLEND);
	glDepthMask(GL_TRUE);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	if (dirty != NULL) {
		long left = dirty->left < 0 ? 0 : dirty->left, top = dirty->top < 0 ? 0 : dirty->top;
		long right = dirty->right > c->width ? c->width : dirty->right;
		long bottom = dirty->bottom > c->height ? c->height : dirty->bottom;

		if (right > left && bottom > top) {
			glEnable(GL_SCISSOR_TEST);
			glScissor((GLint) left, (GLint) (c->height - bottom), (GLsizei) (right - left),
				(GLsizei) (bottom - top));
		}
	}
	glClearColor(c->float_state[kQATag_ColorBG_r], c->float_state[kQATag_ColorBG_g], c->float_state[kQATag_ColorBG_b],
		c->float_state[kQATag_ColorBG_a]);
	glClearDepth(1.0);
	glClear(GL_COLOR_BUFFER_BIT | (c->has_depth ? GL_DEPTH_BUFFER_BIT : 0));
	glDisable(GL_SCISSOR_TEST);
	c->rendering = 1;
	apply_state(c);
	rave_gl_leave(previous);
}

void rave_render_finish(struct rave_context *c, int wait)
{
	CGLContextObj previous = rave_gl_enter(c);

	if (wait) {
		glFinish();
		CGLFlushDrawable(c->gl);
	} else {
		glFlush();
	}
	rave_gl_leave(previous);
}

static void put_vertex(const TQAVGouraud *v)
{
	glColor4f(v->r, v->g, v->b, v->a);
	glVertex3f(v->x, v->y, v->z);
}

void rave_draw_vertices(struct rave_context *c, TQAVertexMode mode, const TQAVGouraud *vertices, unsigned long count)
{
	CGLContextObj previous;
	GLenum primitive;
	unsigned long i;

	if (!c->rendering || count == 0)
		return;
	switch (mode) {
		case kQAVertexMode_Point: primitive = GL_POINTS; break;
		case kQAVertexMode_Line: primitive = GL_LINES; break;
		case kQAVertexMode_Polyline: primitive = GL_LINE_STRIP; break;
		case kQAVertexMode_Tri: primitive = GL_TRIANGLES; break;
		case kQAVertexMode_Strip: primitive = GL_TRIANGLE_STRIP; break;
		case kQAVertexMode_Fan: primitive = GL_TRIANGLE_FAN; break;
		default: return;
	}
	previous = rave_gl_enter(c);
	glBegin(primitive);
	for (i = 0; i < count; i++)
		put_vertex(&vertices[i]);
	glEnd();
	rave_gl_leave(previous);
}

/* The triangles index the vertices of the last QASubmitVerticesGouraud; a triangle with an index outside them is skipped */
void rave_draw_mesh(struct rave_context *c, unsigned long triangles, const TQAIndexedTriangle *mesh)
{
	CGLContextObj previous;
	unsigned long i;

	if (!c->rendering || c->submitted == NULL)
		return;
	previous = rave_gl_enter(c);
	glBegin(GL_TRIANGLES);
	for (i = 0; i < triangles; i++) {
		const unsigned long *index = mesh[i].vertices;

		if (index[0] >= c->submitted_count || index[1] >= c->submitted_count || index[2] >= c->submitted_count)
			continue;
		put_vertex(&c->submitted[index[0]]);
		put_vertex(&c->submitted[index[1]]);
		put_vertex(&c->submitted[index[2]]);
	}
	glEnd();
	rave_gl_leave(previous);
}
