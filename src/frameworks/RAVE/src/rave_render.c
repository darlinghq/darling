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

#include <stdlib.h>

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
		int i;
		CGLContextObj previous = rave_gl_enter(c);

		for (i = 0; i < RAVE_GL_TEXTURES; i++)
			if (c->gl_textures[i].serial != 0)
				glDeleteTextures(1, &c->gl_textures[i].name);
		if (c->chroma_name != 0)
			glDeleteTextures(1, &c->chroma_name);
		rave_gl_leave(previous);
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

/* Fog (kQATag_FogMode and the variables of the fog). The fog depth of a vertex is its w, the reciprocal of its invW:
   RAVE.h describes kQATag_FogMaxDepth as the maximum value of 1.0 / invW, and FogStart and FogEnd are depths in the same
   units, so a vertex that is a distance d from the viewer is fogged by d whatever its z (a perspective z is near 1.0 over
   most of the view). The linear mode takes the depth as it is. The exponential modes take it as a fraction of
   kQATag_FogMaxDepth (GUESS, inference: the formulas in RAVE.h are in terms of a z, and a density of 1.0, which programs
   use, only leaves a scene visible when the depth the density multiplies runs from 0.0 to 1.0). A vertex with an invW of
   zero (a program without perspective) is taken to have a z that is linear in the depth. The mode kQAFogMode_Alpha is not
   offered, and draws as no fog. */
enum { kFog_None = 0, kFog_Alpha = 1, kFog_Linear = 2, kFog_Exp = 3, kFog_Exp2 = 4 };

static int fog_enabled(const struct rave_context *c)
{
	unsigned long mode = c->int_state[kQATag_FogMode];

	return mode == kFog_Linear || mode == kFog_Exp || mode == kFog_Exp2;
}

static float fog_depth(const struct rave_context *c, float z, float inv_w)
{
	float max = c->float_state[kQATag_FogMaxDepth];
	int linear = c->int_state[kQATag_FogMode] == kFog_Linear;
	float depth;

	if (inv_w > 0.0f)
		depth = 1.0f / inv_w;
	else
		depth = max > 0.0f ? z * max : z;
	if (!linear && max > 0.0f)
		depth /= max;
	return depth;
}

static void apply_fog(struct rave_context *c)
{
	GLfloat color[4];

	if (!fog_enabled(c)) {
		glDisable(GL_FOG);
		return;
	}
	color[0] = c->float_state[kQATag_FogColor_r];
	color[1] = c->float_state[kQATag_FogColor_g];
	color[2] = c->float_state[kQATag_FogColor_b];
	color[3] = c->float_state[kQATag_FogColor_a];
	glFogi(GL_FOG_COORDINATE_SOURCE, GL_FOG_COORDINATE);
	glFogfv(GL_FOG_COLOR, color);
	switch (c->int_state[kQATag_FogMode]) {
		case kFog_Linear:
			glFogi(GL_FOG_MODE, GL_LINEAR);
			glFogf(GL_FOG_START, c->float_state[kQATag_FogStart]);
			glFogf(GL_FOG_END, c->float_state[kQATag_FogEnd]);
			break;
		case kFog_Exp:
			glFogi(GL_FOG_MODE, GL_EXP);
			glFogf(GL_FOG_DENSITY, c->float_state[kQATag_FogDensity]);
			break;
		default:
			glFogi(GL_FOG_MODE, GL_EXP2);
			glFogf(GL_FOG_DENSITY, c->float_state[kQATag_FogDensity]);
			break;
	}
	glEnable(GL_FOG);
}

/* The alpha test (kQATag_AlphaTestFunc against kQATag_AlphaTestRef): a pixel is drawn when its alpha passes */
static void apply_alpha_test(struct rave_context *c)
{
	GLenum func;

	switch (c->int_state[kQATag_AlphaTestFunc]) {
		case kQAAlphaTest_LT: func = GL_LESS; break;
		case kQAAlphaTest_EQ: func = GL_EQUAL; break;
		case kQAAlphaTest_LE: func = GL_LEQUAL; break;
		case kQAAlphaTest_GT: func = GL_GREATER; break;
		case kQAAlphaTest_NE: func = GL_NOTEQUAL; break;
		case kQAAlphaTest_GE: func = GL_GEQUAL; break;
		case kQAAlphaTest_True: func = GL_ALWAYS; break;
		default:
			glDisable(GL_ALPHA_TEST);
			return;
	}
	glAlphaFunc(func, c->float_state[kQATag_AlphaTestRef]);
	glEnable(GL_ALPHA_TEST);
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
	apply_fog(c);
	apply_alpha_test(c);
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
	int custom_initialize;

	if (c->rendering)
		return;
	/* the program's image buffer initialize method takes the place of the clear to the background color: it works on the
	   buffer before the engine's OpenGL context is touched (the program may use OpenGL itself) */
	custom_initialize = rave_notice_call_buffer(c, kQAMethod_ImageBufferInitialize, dirty);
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
	glClear((custom_initialize ? 0 : GL_COLOR_BUFFER_BIT) | (c->has_depth ? GL_DEPTH_BUFFER_BIT : 0));
	glDisable(GL_SCISSOR_TEST);
	if (custom_initialize)
		rave_upload_buffer(c);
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

static void put_vertex(const struct rave_context *c, const TQAVGouraud *v)
{
	glColor4f(v->r, v->g, v->b, v->a);
	if (fog_enabled(c))
		glFogCoordf(fog_depth(c, v->z, v->invW));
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
		put_vertex(c, &vertices[i]);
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
		put_vertex(c, &c->submitted[index[0]]);
		put_vertex(c, &c->submitted[index[1]]);
		put_vertex(c, &c->submitted[index[2]]);
	}
	glEnd();
	rave_gl_leave(previous);
}

/* ---- Textures -------------------------------------------------------------------------------------------- */

/* Makes the engine's texture the bound GL texture of the context's CGL context (which is current), uploading it when
   the context has not drawn with it. Of the cached uploads the least recently used is replaced. */
static int bind_texture(struct rave_context *c, const TQATexture *t)
{
	struct rave_gl_texture *entry = NULL, *oldest = &c->gl_textures[0];
	int i;

	for (i = 0; i < RAVE_GL_TEXTURES; i++) {
		if (c->gl_textures[i].serial == t->serial)
			entry = &c->gl_textures[i];
		if (c->gl_textures[i].used < oldest->used)
			oldest = &c->gl_textures[i];
	}
	if (entry == NULL) {
		entry = oldest;
		if (entry->serial == 0)
			glGenTextures(1, &entry->name);
		entry->serial = t->serial;
		glBindTexture(GL_TEXTURE_2D, entry->name);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		for (i = 0; i < t->levels; i++)
			glTexImage2D(GL_TEXTURE_2D, i, GL_RGBA8, (GLsizei) t->width[i], (GLsizei) t->height[i], 0, GL_RGBA,
				GL_UNSIGNED_BYTE, t->rgba[i]);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, t->levels - 1);
	}
	entry->used = ++c->gl_texture_clock;
	glBindTexture(GL_TEXTURE_2D, entry->name);
	return 1;
}

/* Chroma keying (kQATag_ChromakeyEnable, the color kQATag_Chromakey_r/g/b): the texels of the key color are not drawn. The
   engine draws them as fully transparent black: it uploads a copy of the first level of the texture with those texels
   changed, into a texture of its own, and draws with that level only. A texel counts as the key when each channel is within
   4/255 of it (GUESS: the 5 bit channels of the 16 bit types are expanded to 8 bit, and the key is given in floats).
   Returns 0: the texture has no mipmaps now. */
static int bind_chromakey_texture(struct rave_context *c, const TQATexture *t)
{
	size_t n = (size_t) t->width[0] * (size_t) t->height[0], i;
	unsigned char key[3], *copy = malloc(n * 4);

	if (copy == NULL)
		return t->levels > 1;
	key[0] = (unsigned char) (c->float_state[kQATag_Chromakey_r] * 255.0f + 0.5f);
	key[1] = (unsigned char) (c->float_state[kQATag_Chromakey_g] * 255.0f + 0.5f);
	key[2] = (unsigned char) (c->float_state[kQATag_Chromakey_b] * 255.0f + 0.5f);
	for (i = 0; i < n; i++) {
		const unsigned char *p = t->rgba[0] + i * 4;
		int match = abs((int) p[0] - key[0]) <= 4 && abs((int) p[1] - key[1]) <= 4 && abs((int) p[2] - key[2]) <= 4;

		copy[i * 4] = match ? 0 : p[0];
		copy[i * 4 + 1] = match ? 0 : p[1];
		copy[i * 4 + 2] = match ? 0 : p[2];
		copy[i * 4 + 3] = match ? 0 : p[3];
	}
	if (c->chroma_name == 0)
		glGenTextures(1, &c->chroma_name);
	glBindTexture(GL_TEXTURE_2D, c->chroma_name);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei) t->width[0], (GLsizei) t->height[0], 0, GL_RGBA, GL_UNSIGNED_BYTE,
		copy);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
	free(copy);
	return 0;
}

/* The texture state of a draw: the filter, the wrapping and the texture operation (kQATag_TextureOp). Returns the
   operation mask, or -1 when no texture is set and the vertices are drawn with their colors only.
   - none: the texel replaces the color, its alpha scaled by the vertex alpha;
   - kQATextureOp_Modulate: the texel color is scaled by the vertex's kd;
   - kQATextureOp_Highlight: the vertex's ks is added;
   - kQATextureOp_Decal: the vertex color shows where the texel is transparent. GL has no mode for decal together with
     modulation: then only the decal is done. */
static long setup_texture(struct rave_context *c)
{
	const TQATexture *t = c->ptr_state[0];
	unsigned long ops = c->int_state[kQATag_TextureOp], filter = c->int_state[kQATag_TextureFilter];
	int mip;

	if (t == NULL)
		return -1;
	bind_texture(c, t);
	mip = t->levels > 1;
	if (c->int_state[kQATag_ChromakeyEnable])
		mip = bind_chromakey_texture(c, t);
	glEnable(GL_TEXTURE_2D);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, (ops & kQATextureOp_Decal) ? GL_DECAL : GL_MODULATE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter == kQATextureFilter_Fast ? GL_NEAREST : GL_LINEAR);
	if (filter == kQATextureFilter_Fast)
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mip ? GL_NEAREST_MIPMAP_NEAREST : GL_NEAREST);
	else if (filter == kQATextureFilter_Mid)
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mip ? GL_LINEAR_MIPMAP_NEAREST : GL_LINEAR);
	else
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mip ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, c->int_state[kQATagGL_TextureWrapU] ? GL_CLAMP_TO_EDGE : GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, c->int_state[kQATagGL_TextureWrapV] ? GL_CLAMP_TO_EDGE : GL_REPEAT);
	if (ops & kQATextureOp_Highlight)
		glEnable(GL_COLOR_SUM);
	return (long) ops;
}

static void put_texture_vertex(const struct rave_context *c, const TQAVTexture *v, long ops)
{
	if (fog_enabled(c))
		glFogCoordf(fog_depth(c, v->z, v->invW));
	if (ops < 0) {
		glColor4f(v->r, v->g, v->b, v->a);
	} else {
		if (ops & kQATextureOp_Decal)
			glColor4f(v->r, v->g, v->b, v->a);
		else if (ops & kQATextureOp_Modulate)
			glColor4f(v->kd_r, v->kd_g, v->kd_b, v->a);
		else
			glColor4f(1.0f, 1.0f, 1.0f, v->a);
		if (ops & kQATextureOp_Highlight)
			glSecondaryColor3f(v->ks_r, v->ks_g, v->ks_b);
		/* u/w, v/w and 1/w: the divide by q of the texture coordinates gives u and v with the perspective correction */
		glTexCoord4f(v->uOverW, v->vOverW, 0.0f, v->invW);
	}
	glVertex3f(v->x, v->y, v->z);
}

static void end_texture(void)
{
	glDisable(GL_COLOR_SUM);
	glDisable(GL_TEXTURE_2D);
}

void rave_draw_texture_vertices(struct rave_context *c, TQAVertexMode mode, const TQAVTexture *vertices,
	unsigned long count)
{
	CGLContextObj previous;
	GLenum primitive;
	unsigned long i;
	long ops;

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
	ops = setup_texture(c);
	glBegin(primitive);
	for (i = 0; i < count; i++)
		put_texture_vertex(c, &vertices[i], ops);
	glEnd();
	end_texture();
	rave_gl_leave(previous);
}

void rave_draw_texture_mesh(struct rave_context *c, unsigned long triangles, const TQAIndexedTriangle *mesh)
{
	CGLContextObj previous;
	unsigned long i;
	long ops;

	if (!c->rendering || c->submitted_texture == NULL)
		return;
	previous = rave_gl_enter(c);
	ops = setup_texture(c);
	glBegin(GL_TRIANGLES);
	for (i = 0; i < triangles; i++) {
		const unsigned long *index = mesh[i].vertices;

		if (index[0] >= c->submitted_texture_count || index[1] >= c->submitted_texture_count ||
			index[2] >= c->submitted_texture_count)
			continue;
		put_texture_vertex(c, &c->submitted_texture[index[0]], ops);
		put_texture_vertex(c, &c->submitted_texture[index[1]], ops);
		put_texture_vertex(c, &c->submitted_texture[index[2]], ops);
	}
	glEnd();
	end_texture();
	rave_gl_leave(previous);
}

/* ---- Bitmaps and the image buffer ------------------------------------------------------------------------ */

/* QADrawBitmap: the bitmap's upper left corner is at the vertex's x and y, and its z is the vertex's; the vertex's alpha
   scales the alpha of the bitmap's pixels and its color is not used (the pixel types of the engine's bitmaps are color
   ones). The bitmap is scaled by kQATag_BitmapScale_x and _y, which a context that is rendered at another size than it is
   shown at uses to keep a bitmap its size on the screen. */
void rave_draw_bitmap(struct rave_context *c, const TQAVGouraud *v, const TQABitmap *bitmap)
{
	CGLContextObj previous;
	float x0 = v->x, y0 = v->y, x1, y1;
	unsigned long filter = c->int_state[kQATag_BitmapFilter];

	if (!c->rendering || bitmap == NULL)
		return;
	x1 = x0 + (float) bitmap->image.width[0] * c->float_state[kQATag_BitmapScale_x];
	y1 = y0 + (float) bitmap->image.height[0] * c->float_state[kQATag_BitmapScale_y];
	previous = rave_gl_enter(c);
	bind_texture(c, &bitmap->image);
	glEnable(GL_TEXTURE_2D);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter == kQATextureFilter_Fast ? GL_NEAREST : GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter == kQATextureFilter_Fast ? GL_NEAREST : GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glColor4f(1.0f, 1.0f, 1.0f, v->a);
	if (fog_enabled(c))
		glFogCoordf(fog_depth(c, v->z, v->invW));
	glBegin(GL_QUADS);
	glTexCoord2f(0.0f, 0.0f); glVertex3f(x0, y0, v->z);
	glTexCoord2f(1.0f, 0.0f); glVertex3f(x1, y0, v->z);
	glTexCoord2f(1.0f, 1.0f); glVertex3f(x1, y1, v->z);
	glTexCoord2f(0.0f, 1.0f); glVertex3f(x0, y1, v->z);
	glEnd();
	glDisable(GL_TEXTURE_2D);
	rave_gl_leave(previous);
}

/* The render buffer's pixels as the color buffer of the frame that starts (the context is current): what the program's image
   buffer initialize method left. The depth and the blending do not take part. */
void rave_upload_buffer(struct rave_context *c)
{
	size_t row = (size_t) c->width * 4;
	unsigned char *rgba = malloc(row * (size_t) c->height);
	long x, y;

	if (rgba == NULL)
		return;
	/* the render buffer holds alpha, red, green, blue with the top row first; OpenGL takes the bottom row first */
	for (y = 0; y < c->height; y++) {
		const unsigned char *source = c->buffer + (size_t) y * row;
		unsigned char *dest = rgba + (size_t) (c->height - 1 - y) * row;

		for (x = 0; x < c->width; x++, source += 4, dest += 4) {
			dest[0] = source[1]; dest[1] = source[2]; dest[2] = source[3]; dest[3] = source[0];
		}
	}
	glDisable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_FOG);
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_SCISSOR_TEST);
	glDepthMask(GL_FALSE);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glWindowPos2i(0, 0);
	glDrawPixels((GLsizei) c->width, (GLsizei) c->height, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	free(rgba);
}
