// Copyright (C) 2026 Lubos Dolezel
// A program for 32-bit PowerPC (Mac OS X 10.5) that uses QuickDraw 3D RAVE through RAVE.framework, the way a PowerPC
// program of the classic Mac OS does: it finds an engine, creates a draw context on a memory device, renders, and
// reads the pixels the engine writes into the device. The methods of the draw context are called as a PEF fragment
// calls them: the pointers in the context are addresses of transition vectors, whose first word is the code.
//
// Run it in the guest (DARLING_EMU_GUESTS has ppc): `darling shell <program>` prints a line for each check and "PASS".
#include "RAVE.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

// cond is evaluated once
#define CHECK(cond, ...) do { \
		int passed_ = (cond); \
		printf("%s: ", passed_ ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
		if (!passed_) failures++; \
	} while (0)

// The method of a draw context as a PEF call sees it: the pointer is a transition vector, {code, TOC}
#define METHOD(c, field, type) ((type) (*(void **) (c)->field))

static void setFloat(TQADrawContext *c, TQATagFloat t, float v) { METHOD(c, setFloat, TQASetFloat)(c, t, v); }
static void setInt(TQADrawContext *c, TQATagInt t, unsigned long v) { METHOD(c, setInt, TQASetInt)(c, t, v); }
static float getFloat(TQADrawContext *c, TQATagFloat t) { return METHOD(c, getFloat, TQAGetFloat)(c, t); }
static unsigned long getInt(TQADrawContext *c, TQATagInt t) { return METHOD(c, getInt, TQAGetInt)(c, t); }
static void renderStart(TQADrawContext *c, const TQARect *r) { METHOD(c, renderStart, TQARenderStart)(c, r, NULL); }
static TQAError renderEnd(TQADrawContext *c, const TQARect *r) { return METHOD(c, renderEnd, TQARenderEnd)(c, r); }

static TQAVGouraud vertex(float x, float y, float z, float r, float g, float b, float a)
{
	TQAVGouraud v;
	memset(&v, 0, sizeof v);
	v.x = x; v.y = y; v.z = z; v.invW = 1.0f / (z + 1.0f);
	v.r = r; v.g = g; v.b = b; v.a = a;
	return v;
}

// A rectangle of one color: two triangles
static void quad(TQADrawContext *c, float x0, float y0, float x1, float y1, float z, float r, float g, float b, float a)
{
	TQAVGouraud v0 = vertex(x0, y0, z, r, g, b, a), v1 = vertex(x1, y0, z, r, g, b, a);
	TQAVGouraud v2 = vertex(x1, y1, z, r, g, b, a), v3 = vertex(x0, y1, z, r, g, b, a);
	METHOD(c, drawTriGouraud, TQADrawTriGouraud)(c, &v0, &v1, &v2, kQATriFlags_None);
	METHOD(c, drawTriGouraud, TQADrawTriGouraud)(c, &v0, &v2, &v3, kQATriFlags_None);
}

enum { W = 64, H = 32 };

// A memory device of ARGB32 pixels
static TQADevice deviceFor(void *base, TQAImagePixelType type, long rowBytes)
{
	TQADevice d;
	memset(&d, 0, sizeof d);
	d.deviceType = kQADeviceMemory;
	d.device.memoryDevice.rowBytes = rowBytes;
	d.device.memoryDevice.pixelType = type;
	d.device.memoryDevice.width = W;
	d.device.memoryDevice.height = H;
	d.device.memoryDevice.baseAddr = base;
	return d;
}

static const unsigned char *pixel(const unsigned char *base, int x, int y)
{
	return base + (size_t) y * W * 4 + (size_t) x * 4;
}

static int near(int a, int b) { return abs(a - b) <= 2; }

int main(void)
{
	static unsigned char target[W * H * 4];
	TQADevice device = deviceFor(target, kQAPixel_ARGB32, W * 4);
	TQARect all = { 0, W, 0, H };   // left, right, top, bottom
	TQAEngine *engine;
	TQADrawContext *ctx = NULL;
	unsigned long features = 0;
	long value = -1;
	char name[64];

	// Engine discovery
	engine = QADeviceGetFirstEngine(&device);
	CHECK(engine != NULL, "QADeviceGetFirstEngine finds an engine for an ARGB32 memory device");
	CHECK(engine != NULL && QADeviceGetNextEngine(&device, engine) == NULL, "there is no second engine");
	CHECK(engine != NULL && QAEngineCheckDevice(engine, &device) == kQANoErr, "QAEngineCheckDevice accepts the device");
	if (engine == NULL)
		return 1;
	CHECK(QAEngineGestalt(engine, kQAGestalt_FastFeatures, &features) == kQANoErr && (features & kQAFast_Gouraud),
	      "kQAGestalt_FastFeatures has Gouraud triangles (0x%lx)", features);
	CHECK(QAEngineGestalt(engine, kQAGestalt_OptionalFeatures, &features) == kQANoErr && (features & kQAOptional_Blend) &&
	      !(features & kQAOptional_Texture), "kQAGestalt_OptionalFeatures: blending, no texture mapping yet (0x%lx)", features);
	CHECK(QAEngineGestalt(engine, kQAGestalt_VendorID, &value) == kQANoErr && value == kQAVendor_Apple,
	      "kQAGestalt_VendorID");
	CHECK(QAEngineGestalt(engine, kQAGestalt_ASCIIName, name) == kQANoErr, "kQAGestalt_ASCIIName (%s)", name);
	{
		long length = -1;
		QAEngineGestalt(engine, kQAGestalt_ASCIINameLength, &length);
		CHECK(length == (long) strlen(name), "kQAGestalt_ASCIINameLength matches the name");
	}
	CHECK(QAEngineGestalt(engine, (TQAGestaltSelector) 999, &value) == kQAGestaltUnknown,
	      "an unknown gestalt selector is kQAGestaltUnknown");
	CHECK(QAEngineGestalt(engine, kQAGestalt_VendorID, NULL) == kQAParamErr, "a NULL response is kQAParamErr");

	// Devices the engine cannot draw to
	{
		TQADevice gdevice, bad = deviceFor(target, kQAPixel_CL8, W);
		memset(&gdevice, 0, sizeof gdevice);
		gdevice.deviceType = kQADeviceGDevice;
		CHECK(QADeviceGetFirstEngine(&gdevice) == NULL, "no engine for a GDevice yet");
		CHECK(QAEngineCheckDevice(engine, &bad) == kQANotSupported, "a CL8 memory device is kQANotSupported");
		bad = deviceFor(NULL, kQAPixel_ARGB32, W * 4);
		CHECK(QAEngineCheckDevice(engine, &bad) == kQAParamErr, "a memory device with no base address is kQAParamErr");
	}

	// Draw context creation
	CHECK(QADrawContextNew(&device, &all, NULL, engine, kQAContext_None, NULL) == kQAParamErr, "a NULL result pointer");
	{
		TQARect outside = { 0, W + 1, 0, H };
		TQAClip clip;
		memset(&clip, 0, sizeof clip);
		ctx = (TQADrawContext *) 1;
		CHECK(QADrawContextNew(&device, &outside, NULL, engine, kQAContext_None, &ctx) == kQAParamErr && ctx == NULL,
		      "a rectangle outside the device is kQAParamErr and the result is NULL");
		CHECK(QADrawContextNew(&device, &all, &clip, engine, kQAContext_None, &ctx) == kQAParamErr,
		      "a clip with a memory device is kQAParamErr");
		CHECK(QADrawContextNew(&device, &all, NULL, engine, kQAContext_Cache, &ctx) == kQANotSupported && ctx == NULL,
		      "a draw context cache is kQANotSupported");
	}
	CHECK(QADrawContextNew(&device, &all, NULL, engine, kQAContext_None, &ctx) == kQANoErr && ctx != NULL,
	      "QADrawContextNew on the whole device");
	if (ctx == NULL)
		return 1;
	CHECK(ctx->version == kQAVersion_1_6, "the context has the 1.6 version");

	// State variables: defaults, clamping, read-only variables
	CHECK(getInt(ctx, kQATag_ZFunction) == kQAZFunction_LT, "the default z function of a z-buffered context is LT");
	CHECK(getInt(ctx, kQATag_Blend) == kQABlend_PreMultiply, "the default blending is premultiplied");
	CHECK(getFloat(ctx, kQATag_Width) == 1.0f, "the default width is 1.0");
	CHECK(getFloat(ctx, kQATag_ColorBG_a) == 0.0f && getFloat(ctx, kQATag_ColorBG_r) == 0.0f,
	      "the default background is transparent black");
	setFloat(ctx, kQATag_Width, 500.0f);
	CHECK(getFloat(ctx, kQATag_Width) == (float) kQAMaxWidth, "the width is limited to kQAMaxWidth");
	setFloat(ctx, kQATag_ColorBG_r, 2.0f);
	CHECK(getFloat(ctx, kQATag_ColorBG_r) == 1.0f, "a background channel is limited to 1.0");
	setFloat(ctx, kQATag_ZMinOffset, 5.0f);
	CHECK(getFloat(ctx, kQATag_ZMinOffset) == 0.0f, "kQATag_ZMinOffset is read only");
	setFloat(ctx, kQATag_Width, 1.0f);
	setFloat(ctx, kQATag_ColorBG_r, 0.0f);

	// A frame: blue background, a near red quad over a far green one drawn after it
	setFloat(ctx, kQATag_ColorBG_a, 1.0f);
	setFloat(ctx, kQATag_ColorBG_b, 1.0f);
	memset(target, 0xEE, sizeof target);
	renderStart(ctx, NULL);
	quad(ctx, 8, 4, 40, 20, 0.2f, 1, 0, 0, 1);     // near, red
	quad(ctx, 24, 8, 56, 28, 0.8f, 0, 1, 0, 1);    // far, green, drawn later: hidden where the red is
	CHECK(renderEnd(ctx, NULL) == kQANoErr, "QARenderEnd");
	{
		const unsigned char *bg = pixel(target, 2, 2), *red = pixel(target, 12, 8), *both = pixel(target, 30, 12),
		                    *green = pixel(target, 50, 24);
		CHECK(bg[0] == 255 && bg[1] == 0 && bg[2] == 0 && bg[3] == 255, "background is opaque blue (ARGB %u %u %u %u)",
		      bg[0], bg[1], bg[2], bg[3]);
		CHECK(red[0] == 255 && red[1] == 255 && red[2] == 0 && red[3] == 0, "near quad is red (%u %u %u %u)", red[0],
		      red[1], red[2], red[3]);
		CHECK(both[1] == 255 && both[2] == 0, "where the quads overlap the nearer red one wins (%u %u %u)", both[1],
		      both[2], both[3]);
		CHECK(green[1] == 0 && green[2] == 255 && green[3] == 0, "far quad is green where nothing is nearer (%u %u %u)",
		      green[1], green[2], green[3]);
		// RAVE's y axis points down from the upper left corner: the quads are in the upper rows of the buffer
		CHECK(pixel(target, 12, H - 3)[3] == 255, "the bottom rows are only background (y axis down)");
	}

	// The z function: with no z test the later quad wins
	setInt(ctx, kQATag_ZFunction, kQAZFunction_None);
	CHECK(getInt(ctx, kQATag_ZFunction) == kQAZFunction_None, "kQATag_ZFunction is set");
	renderStart(ctx, NULL);
	quad(ctx, 8, 4, 40, 20, 0.2f, 1, 0, 0, 1);
	quad(ctx, 24, 8, 56, 28, 0.8f, 0, 1, 0, 1);
	renderEnd(ctx, NULL);
	CHECK(pixel(target, 30, 12)[1] == 0 && pixel(target, 30, 12)[2] == 255,
	      "with kQAZFunction_None the later (far, green) quad is on top (%u %u)", pixel(target, 30, 12)[1],
	      pixel(target, 30, 12)[2]);
	setInt(ctx, kQATag_ZFunction, kQAZFunction_LT);

	// Premultiplied transparency over the background: a white quad of alpha 0.5, color premultiplied
	renderStart(ctx, NULL);
	quad(ctx, 0, 0, 16, 16, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f);
	renderEnd(ctx, NULL);
	{
		const unsigned char *p = pixel(target, 4, 4);
		CHECK(near(p[1], 128) && near(p[2], 128) && near(p[3], 255) && p[0] == 255,
		      "premultiplied blend: 0.5 of white over blue is (128 128 255) (%u %u %u %u)", p[0], p[1], p[2], p[3]);
	}
	setInt(ctx, kQATag_Blend, kQABlend_Interpolate);
	renderStart(ctx, NULL);
	quad(ctx, 0, 0, 16, 16, 0.5f, 1.0f, 1.0f, 1.0f, 0.5f);
	renderEnd(ctx, NULL);
	{
		const unsigned char *p = pixel(target, 4, 4);
		CHECK(near(p[1], 128) && near(p[2], 128) && near(p[3], 255),
		      "interpolated blend: white of alpha 0.5 over blue is (128 128 255) (%u %u %u)", p[1], p[2], p[3]);
	}
	setInt(ctx, kQATag_Blend, kQABlend_PreMultiply);

	// Vertex arrays: a strip of two triangles and a fan, and a mesh from submitted vertices
	{
		TQAVGouraud strip[4] = { vertex(0, 0, 0.5f, 0, 1, 0, 1), vertex(0, 10, 0.5f, 0, 1, 0, 1),
			vertex(10, 0, 0.5f, 0, 1, 0, 1), vertex(10, 10, 0.5f, 0, 1, 0, 1) };
		TQAVGouraud fan[4] = { vertex(40, 20, 0.5f, 1, 1, 0, 1), vertex(30, 20, 0.5f, 1, 1, 0, 1),
			vertex(30, 30, 0.5f, 1, 1, 0, 1), vertex(40, 30, 0.5f, 1, 1, 0, 1) };
		TQAVGouraud mesh[4] = { vertex(50, 0, 0.5f, 1, 0, 1, 1), vertex(60, 0, 0.5f, 1, 0, 1, 1),
			vertex(60, 10, 0.5f, 1, 0, 1, 1), vertex(50, 10, 0.5f, 1, 0, 1, 1) };
		TQAIndexedTriangle tris[3] = { { 0, { 0, 1, 2 } }, { 0, { 0, 2, 3 } }, { 0, { 0, 1, 99 } } };
		renderStart(ctx, NULL);
		METHOD(ctx, drawVGouraud, TQADrawVGouraud)(ctx, 4, kQAVertexMode_Strip, strip, NULL);
		METHOD(ctx, drawVGouraud, TQADrawVGouraud)(ctx, 4, kQAVertexMode_Fan, fan, NULL);
		METHOD(ctx, submitVerticesGouraud, TQASubmitVerticesGouraud)(ctx, 4, mesh);
		METHOD(ctx, drawTriMeshGouraud, TQADrawTriMeshGouraud)(ctx, 3, tris);
		renderEnd(ctx, NULL);
		CHECK(pixel(target, 3, 3)[2] == 255 && pixel(target, 8, 8)[2] == 255, "a vertex strip covers its quad (green)");
		CHECK(pixel(target, 35, 25)[1] == 255 && pixel(target, 35, 25)[2] == 255 && pixel(target, 35, 25)[3] == 0,
		      "a vertex fan covers its quad (yellow)");
		CHECK(pixel(target, 55, 5)[1] == 255 && pixel(target, 55, 5)[3] == 255, "a triangle mesh covers its quad (magenta)");
	}

	// Lines and points
	{
		TQAVGouraud a = vertex(0, 31.5f, 0.1f, 1, 1, 1, 1), b = vertex(63, 31.5f, 0.1f, 1, 1, 1, 1);
		TQAVGouraud p = vertex(20.5f, 20.5f, 0.1f, 1, 1, 1, 1);
		renderStart(ctx, NULL);
		METHOD(ctx, drawLine, TQADrawLine)(ctx, &a, &b);
		setFloat(ctx, kQATag_Width, 3.0f);
		METHOD(ctx, drawPoint, TQADrawPoint)(ctx, &p);
		renderEnd(ctx, NULL);
		CHECK(pixel(target, 30, 31)[1] == 255 && pixel(target, 30, 31)[3] == 255, "a line is drawn (white)");
		CHECK(pixel(target, 20, 20)[1] == 255 && pixel(target, 21, 21)[1] == 255, "a point of width 3 covers a 3 by 3 area");
		setFloat(ctx, kQATag_Width, 1.0f);
	}

	// kQATag_DontSwap: RenderEnd does not present; QASwapBuffers does
	memset(target, 0xEE, sizeof target);
	setInt(ctx, kQATag_DontSwap, 1);
	renderStart(ctx, NULL);
	quad(ctx, 0, 0, 8, 8, 0.5f, 1, 0, 0, 1);
	renderEnd(ctx, NULL);
	CHECK(target[0] == 0xEE, "with kQATag_DontSwap QARenderEnd leaves the device alone");
	CHECK(METHOD(ctx, swapBuffers, TQASwapBuffers)(ctx, NULL) == kQANoErr && pixel(target, 2, 2)[1] == 255,
	      "QASwapBuffers presents the frame");
	setInt(ctx, kQATag_DontSwap, 0);

	// A frame outside RenderStart and RenderEnd
	CHECK(renderEnd(ctx, NULL) == kQAError, "QARenderEnd without QARenderStart is an error");
	CHECK(METHOD(ctx, flush, TQAFlush)(ctx) == kQANoErr && METHOD(ctx, sync, TQASync)(ctx) == kQANoErr,
	      "QAFlush and QASync outside a frame succeed");

	// The notice methods are stored
	{
		TQANoticeMethod set, got;
		void *ref = NULL;
		memset(&set, 0, sizeof set);
		memset(&got, 0, sizeof got);
		set.standardNoticeMethod = (TQAStandardNoticeMethod) 0x1000;
		CHECK(METHOD(ctx, setNoticeMethod, TQASetNoticeMethod)(ctx, kQAMethod_RenderCompletion, set, (void *) 77) == kQANoErr &&
		      METHOD(ctx, getNoticeMethod, TQAGetNoticeMethod)(ctx, kQAMethod_RenderCompletion, &got, &ref) == kQANoErr &&
		      got.standardNoticeMethod == set.standardNoticeMethod && ref == (void *) 77, "a notice method is stored");
		CHECK(METHOD(ctx, setNoticeMethod, TQASetNoticeMethod)(ctx, (TQAMethodSelector) 9, set, NULL) == kQAParamErr,
		      "an unknown notice selector is kQAParamErr");
	}
	QADrawContextDelete(ctx);

	// A draw context on part of the device, in the 16-bit and RGB32 pixel types
	{
		static unsigned char small[W * H * 4];
		TQARect part = { 8, 40, 4, 20 };
		TQADevice d16 = deviceFor(small, kQAPixel_RGB16, W * 2);
		TQADevice d32 = deviceFor(small, kQAPixel_RGB32, W * 4);
		TQADrawContext *c16 = NULL;
		const unsigned char *p;

		memset(small, 0xEE, sizeof small);
		CHECK(QADrawContextNew(&d16, &part, NULL, engine, kQAContext_None, &c16) == kQANoErr, "a context on part of a 16-bit device");
		setFloat(c16, kQATag_ColorBG_a, 1.0f);
		setFloat(c16, kQATag_ColorBG_r, 1.0f);
		renderStart(c16, NULL);
		quad(c16, 0, 0, 8, 8, 0.5f, 0, 1, 0, 1);
		renderEnd(c16, NULL);
		// 0x7C00 is red and 0x03E0 is green (x:1 r:5 g:5 b:5), big endian
		p = small + (size_t) 16 * W * 2 + 28 * 2;   // the context's (20, 12), away from the quad
		CHECK(p[0] == 0x7C && p[1] == 0x00, "RGB16: the background is red 0x7C00 (%02x%02x)", p[0], p[1]);
		p = small + (size_t) 5 * W * 2 + 10 * 2;    // the context's (2, 1), in the quad
		CHECK(p[0] == 0x03 && p[1] == 0xE0, "RGB16: the quad is green 0x03E0 (%02x%02x)", p[0], p[1]);
		CHECK(small[0] == 0xEE && small[(size_t) 3 * W * 2 + 8 * 2] == 0xEE && small[(size_t) 4 * W * 2 + 7 * 2] == 0xEE &&
		      small[(size_t) 4 * W * 2 + 40 * 2] == 0xEE && small[(size_t) 20 * W * 2 + 20 * 2] == 0xEE,
		      "the pixels outside the rectangle are not touched");
		QADrawContextDelete(c16);
		memset(small, 0xEE, sizeof small);
		CHECK(QADrawContextNew(&d32, &part, NULL, engine, kQAContext_None, &c16) == kQANoErr, "a context on an RGB32 device");
		setFloat(c16, kQATag_ColorBG_a, 1.0f);
		setFloat(c16, kQATag_ColorBG_g, 1.0f);
		renderStart(c16, NULL);
		renderEnd(c16, NULL);
		p = pixel(small, 28, 16);
		CHECK(p[1] == 0 && p[2] == 255 && p[3] == 0, "RGB32: the background is green (%u %u %u %u)", p[0], p[1], p[2], p[3]);
		QADrawContextDelete(c16);
	}

	// Engines can be switched off
	CHECK(QAEngineDisable(kQAVendor_Apple, kQAEngine_AppleSW) == kQANoErr && QADeviceGetFirstEngine(&device) == NULL,
	      "a disabled engine is not found");
	CHECK(QAEngineEnable(kQAVendor_Apple, kQAEngine_AppleSW) == kQANoErr && QADeviceGetFirstEngine(&device) == engine,
	      "an enabled engine is found again");
	CHECK(QAEngineEnable(77, 77) == kQAParamErr, "an unknown engine is kQAParamErr");

	// Textures are not offered yet
	{
		TQATexture *texture = (TQATexture *) 1;
		TQAImage image = { 1, 1, 4, target };
		CHECK(QATextureNew(engine, kQATexture_None, kQAPixel_ARGB32, &image, &texture) == kQANotSupported && texture == NULL,
		      "QATextureNew is kQANotSupported and gives NULL");
	}

	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
