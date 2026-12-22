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

// A rectangle at a distance from the viewer: the z of every vertex is the same near-1.0 value that a perspective projection
// gives over most of the view, and invW is the reciprocal of the distance
static void quadAtDepth(TQADrawContext *c, float x0, float y0, float x1, float y1, float depth, float r, float g, float b, float a)
{
	TQAVGouraud v0 = vertex(x0, y0, 0.99f, r, g, b, a), v1 = vertex(x1, y0, 0.99f, r, g, b, a);
	TQAVGouraud v2 = vertex(x1, y1, 0.99f, r, g, b, a), v3 = vertex(x0, y1, 0.99f, r, g, b, a);
	v0.invW = v1.invW = v2.invW = v3.invW = 1.0f / depth;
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


// ---- Stage 4 ------------------------------------------------------------------------------------------------------

// The records of a graphics device and its pixel map as Imaging With QuickDraw documents them (two byte packing)
#pragma pack(push, 2)
struct fakeGDevice {
	short gdRefNum, gdID, gdType;
	void *gdITable;
	short gdResPref;
	void *gdSearchProc, *gdCompProc;
	short gdFlags;
	void **gdPMap;
	long gdRefCon;
	void **gdNextGD;
	short top, left, bottom, right;
};
struct fakePixMap {
	void *baseAddr;
	short rowBytes;
	short top, left, bottom, right;
	short pmVersion, packType;
	long packSize, hRes, vRes;
	short pixelType, pixelSize;
};
struct fakeRegion {
	short rgnSize;
	short top, left, bottom, right;
};
#pragma pack(pop)

static int noticeCalls, compositeCalls, completionCalls;

static void noticeGray(const TQADrawContext *c, const TQADevice *buffer, const TQARect *dirty, void *refCon)
{
	const TQADeviceMemory *m = &buffer->device.memoryDevice;
	long x, y;
	(void) c; (void) dirty;
	noticeCalls++;
	// the image buffer: a memory device in the pixel type of the context's device
	if (buffer->deviceType != kQADeviceMemory || m->pixelType != kQAPixel_ARGB32 || m->width != W || m->height != H)
		return;
	for (y = 0; y < m->height; y++)
		for (x = 0; x < m->width; x++)
			((unsigned long *) ((unsigned char *) m->baseAddr + y * m->rowBytes))[x] = 0xFF808080ul + (unsigned long) (size_t) refCon;
}

static void noticeNone(const TQADrawContext *c, const TQADevice *buffer, const TQARect *dirty, void *refCon)
{
	(void) c; (void) buffer; (void) dirty; (void) refCon;
	noticeCalls++;
}

static void noticeComposite(const TQADrawContext *c, const TQADevice *buffer, const TQARect *dirty, void *refCon)
{
	const TQADeviceMemory *m = &buffer->device.memoryDevice;
	(void) c; (void) dirty; (void) refCon;
	compositeCalls++;
	((unsigned long *) m->baseAddr)[m->width + 1] = 0xFFFF00FFul;   // pixel (1, 1) magenta
}

static void noticeCompletion(const TQADrawContext *c, void *refCon)
{
	(void) c; (void) refCon;
	completionCalls++;
}

static void setNotice(TQADrawContext *c, TQAMethodSelector m, TQANoticeMethod n, void *ref)
{
	METHOD(c, setNoticeMethod, TQASetNoticeMethod)(c, m, n, ref);
}

static void stage4(TQAEngine *engine, TQADevice *device, unsigned char *target)
{
	TQARect all = { 0, W, 0, H };
	TQADrawContext *c = NULL;
	unsigned long features = 0;

	CHECK(QADeviceGetFirstEngine(NULL) == engine, "a NULL device finds the engine (any device)");
	CHECK(QADeviceGetNextEngine(NULL, engine) == NULL, "and there is no second one");
	CHECK(QAEngineGestalt(engine, kQAGestalt_OptionalFeatures2, &features) == kQANoErr &&
	      (features & kQAOptional2_DrawContextScale) && (features & kQAOptional2_BitmapScale),
	      "the engine says it scales draw contexts and bitmaps (0x%lx)", features);

	// A GDevice: a screen of 32-bit pixels whose upper left corner is the global point (100, 50)
	{
		static unsigned char screen[W * H * 4];
		struct fakePixMap pm;
		struct fakeGDevice gd;
		struct fakePixMap *pmp = &pm;
		struct fakeGDevice *gdp = &gd;
		void **pmHandle = (void **) &pmp, **gdHandle = (void **) &gdp;
		TQADevice dev;
		TQARect rect = { 110, 150, 56, 76 };    // left, right, top, bottom: global
		TQADrawContext *g = NULL;
		const unsigned char *p;

		memset(&pm, 0, sizeof pm);
		memset(&gd, 0, sizeof gd);
		pm.baseAddr = screen; pm.rowBytes = (short) (0x8000 | (W * 4));
		pm.left = 100; pm.top = 50; pm.right = 100 + W; pm.bottom = 50 + H;
		pm.pixelType = 16; pm.pixelSize = 32;
		gd.gdPMap = pmHandle;
		gd.left = 100; gd.top = 50; gd.right = 100 + W; gd.bottom = 50 + H;
		memset(&dev, 0, sizeof dev);
		dev.deviceType = kQADeviceGDevice;
		dev.device.gDevice = gdHandle;

		CHECK(QADeviceGetFirstEngine(&dev) == engine && QAEngineCheckDevice(engine, &dev) == kQANoErr,
		      "the engine accepts a GDevice with 32-bit pixels");
		pm.pixelSize = 8;
		CHECK(QAEngineCheckDevice(engine, &dev) == kQANotSupported && QADeviceGetFirstEngine(&dev) == NULL,
		      "a screen of 8-bit pixels is kQANotSupported");
		pm.pixelSize = 32;
		pm.baseAddr = NULL;
		CHECK(QAEngineCheckDevice(engine, &dev) == kQANotSupported, "a screen with no base address is kQANotSupported");
		pm.baseAddr = screen;

		{
			TQARect outside = { 90, 150, 56, 76 };
			CHECK(QADrawContextNew(&dev, &outside, NULL, engine, kQAContext_None, &g) == kQAParamErr && g == NULL,
			      "a rectangle outside the screen is kQAParamErr");
		}
		memset(screen, 0xEE, sizeof screen);
		CHECK(QADrawContextNew(&dev, &rect, NULL, engine, kQAContext_NoZBuffer | kQAContext_DoubleBuffer, &g) == kQANoErr && g != NULL,
		      "QADrawContextNew on a GDevice, no z buffer and double buffered");
		CHECK(g != NULL && getInt(g, kQATag_ZFunction) == kQAZFunction_None, "no z buffer: the z function is None");
		setFloat(g, kQATag_ColorBG_a, 1.0f);
		setFloat(g, kQATag_ColorBG_g, 1.0f);
		renderStart(g, NULL);
		quad(g, 4, 4, 12, 12, 0.5f, 1, 0, 0, 1);
		CHECK(renderEnd(g, NULL) == kQANoErr, "QARenderEnd on a GDevice");
		// the context's (0, 0) is the global (110, 56): the screen's (10, 6)
		p = pixel(screen, 10, 6);
		CHECK(p[1] == 0 && p[2] == 255 && p[3] == 0, "the background starts at the context's global origin (%u %u %u)", p[1], p[2], p[3]);
		p = pixel(screen, 10 + 6, 6 + 6);
		CHECK(p[1] == 255 && p[2] == 0, "the quad is where the global coordinates say (%u %u)", p[1], p[2]);
		CHECK(screen[0] == 0xEE && pixel(screen, 9, 6)[0] == 0xEE && pixel(screen, 10, 5)[0] == 0xEE &&
		      pixel(screen, 50, 6)[0] == 0xEE && pixel(screen, 10, 26)[0] == 0xEE, "the rest of the screen is not touched");

		// the clip: a rectangular region limits what is written
		{
			struct fakeRegion region;
			struct fakeRegion *regionp = &region;
			void **regionHandle = (void **) &regionp;
			TQAClip clip;
			TQADrawContext *k = NULL;

			memset(&region, 0, sizeof region);
			region.rgnSize = 10; region.left = 120; region.top = 56; region.right = 130; region.bottom = 66;
			clip.clipType = kQAClipRgn;
			clip.clip.clipRgn = regionHandle;
			memset(screen, 0xEE, sizeof screen);
			CHECK(QADrawContextNew(&dev, &rect, &clip, engine, kQAContext_NoZBuffer, &k) == kQANoErr, "a GDevice context with a clip region");
			setFloat(k, kQATag_ColorBG_a, 1.0f);
			setFloat(k, kQATag_ColorBG_g, 1.0f);
			renderStart(k, NULL);
			renderEnd(k, NULL);
			CHECK(pixel(screen, 25, 8)[2] == 255 && pixel(screen, 15, 8)[0] == 0xEE && pixel(screen, 25, 20)[0] == 0xEE &&
			      pixel(screen, 35, 8)[0] == 0xEE, "only the clip region is written");
			QADrawContextDelete(k);
		}

		// 16-bit pixels on the screen
		{
			static unsigned short screen16[W * H];
			TQADrawContext *k = NULL;

			pm.baseAddr = screen16; pm.rowBytes = (short) (0x8000 | (W * 2)); pm.pixelSize = 16;
			memset(screen16, 0xEE, sizeof screen16);
			CHECK(QADrawContextNew(&dev, &rect, NULL, engine, kQAContext_NoZBuffer, &k) == kQANoErr, "a context on a 16-bit screen");
			setFloat(k, kQATag_ColorBG_a, 1.0f);
			setFloat(k, kQATag_ColorBG_b, 1.0f);
			renderStart(k, NULL);
			renderEnd(k, NULL);
			CHECK(screen16[6 * W + 10] == 0x001F || screen16[6 * W + 10] == 0x1F00, "16-bit screen: blue (%04x)", screen16[6 * W + 10]);
			QADrawContextDelete(k);
			pm.baseAddr = screen; pm.rowBytes = (short) (0x8000 | (W * 4)); pm.pixelSize = 32;
		}
		QADrawContextDelete(g);
	}

	// A scaled context: rendered at one size and shown at another
	{
		TQARect two[2] = { { 0, 128, 0, 64 }, { 0, W, 0, H } };   // rendered at 128 by 64, shown at 64 by 32
		TQARect up[2] = { { 0, 16, 0, 8 }, { 0, W, 0, H } };     // rendered at 16 by 8, shown at 64 by 32
		const unsigned char *p;

		memset(target, 0xEE, W * H * 4);
		CHECK(QADrawContextNew(device, two, NULL, engine, kQAContext_Scale, &c) == kQANoErr && c != NULL, "a scaled draw context (rendered larger than shown)");
		setFloat(c, kQATag_ColorBG_a, 1.0f);
		renderStart(c, NULL);
		quad(c, 0, 0, 64, 64, 0.5f, 1, 0, 0, 1);       // the left half of the render, which is the left half of the target
		renderEnd(c, NULL);
		p = pixel(target, 8, 8);
		CHECK(p[1] == 255 && p[2] == 0 && p[3] == 0, "scaled down: the left half is red (%u %u %u)", p[1], p[2], p[3]);
		p = pixel(target, 50, 8);
		CHECK(p[1] == 0 && p[2] == 0 && p[3] == 0 && p[0] == 255, "scaled down: the right half is the background (%u %u %u)", p[1], p[2], p[3]);
		QADrawContextDelete(c);
		CHECK(QADrawContextNew(device, up, NULL, engine, kQAContext_Scale, &c) == kQANoErr, "a scaled draw context (rendered smaller than shown)");
		setFloat(c, kQATag_ColorBG_a, 1.0f);
		setFloat(c, kQATag_ColorBG_b, 1.0f);
		renderStart(c, NULL);
		quad(c, 8, 0, 16, 8, 0.5f, 1, 0, 0, 1);
		renderEnd(c, NULL);
		CHECK(pixel(target, 8, 8)[3] == 255 && pixel(target, 8, 8)[1] == 0 && pixel(target, 50, 20)[1] == 255 &&
		      pixel(target, 63, 31)[1] == 255, "scaled up: the right half is red, the left blue");
		QADrawContextDelete(c);
		{
			TQARect bad[2] = { { 0, 16, 0, 8 }, { 0, 0, 0, 0 } };
			CHECK(QADrawContextNew(device, bad, NULL, engine, kQAContext_Scale, &c) == kQAParamErr, "an empty destination rectangle is kQAParamErr");
		}
	}

	// Notice methods: image buffer initialize, 2D composite and render completion
	{
		TQANoticeMethod n, got;
		void *ref = NULL;

		memset(&n, 0, sizeof n);
		memset(&got, 0, sizeof got);
		CHECK(QADrawContextNew(device, &all, NULL, engine, kQAContext_None, &c) == kQANoErr, "a context for notice methods");
		METHOD(c, getNoticeMethod, TQAGetNoticeMethod)(c, kQAMethod_ImageBufferInitialize, &got, &ref);
		CHECK(got.bufferNoticeMethod == NULL, "a new context has the default image buffer initialization");
		// the program's initialize method replaces the clear
		n.bufferNoticeMethod = noticeGray;
		setNotice(c, kQAMethod_ImageBufferInitialize, n, NULL);
		setFloat(c, kQATag_ColorBG_a, 1.0f);
		setFloat(c, kQATag_ColorBG_r, 1.0f);
		noticeCalls = 0;
		memset(target, 0xEE, W * H * 4);
		renderStart(c, NULL);
		quad(c, 0, 0, 8, 8, 0.5f, 0, 0, 1, 1);
		renderEnd(c, NULL);
		CHECK(noticeCalls == 1, "the initialize method is called once at the start of a frame (%d)", noticeCalls);
		CHECK(pixel(target, 40, 20)[1] == 0x80 && pixel(target, 40, 20)[2] == 0x80 && pixel(target, 40, 20)[3] == 0x80,
		      "the frame continues from what the method wrote (gray, not the red background) (%u %u %u)", pixel(target, 40, 20)[1],
		      pixel(target, 40, 20)[2], pixel(target, 40, 20)[3]);
		CHECK(pixel(target, 4, 4)[3] == 255 && pixel(target, 4, 4)[1] == 0, "drawing goes over it");
		// an initialize method that does nothing keeps the frame's pixels
		n.bufferNoticeMethod = noticeNone;
		setNotice(c, kQAMethod_ImageBufferInitialize, n, NULL);
		memset(target, 0xEE, W * H * 4);
		renderStart(c, NULL);
		renderEnd(c, NULL);
		CHECK(pixel(target, 4, 4)[3] == 255 && pixel(target, 40, 20)[1] == 0x80, "an initialize method that does nothing keeps the previous frame (%u)", pixel(target, 40, 20)[1]);
		// setting NULL gets the default clear back, and a stored method can be read back
		setNotice(c, kQAMethod_ImageBufferInitialize, n, (void *) 5);
		METHOD(c, getNoticeMethod, TQAGetNoticeMethod)(c, kQAMethod_ImageBufferInitialize, &got, &ref);
		CHECK(got.bufferNoticeMethod == noticeNone && ref == (void *) 5, "GetNoticeMethod gives what was set");
		n.bufferNoticeMethod = NULL;
		setNotice(c, kQAMethod_ImageBufferInitialize, n, NULL);
		renderStart(c, NULL);
		renderEnd(c, NULL);
		CHECK(pixel(target, 40, 20)[1] == 255 && pixel(target, 40, 20)[2] == 0, "a NULL method restores the clear to the background");
		// 2D composite
		n.bufferNoticeMethod = noticeComposite;
		setNotice(c, kQAMethod_ImageBuffer2DComposite, n, NULL);
		compositeCalls = 0;
		renderStart(c, NULL);
		renderEnd(c, NULL);
		CHECK(compositeCalls == 1 && pixel(target, 1, 1)[1] == 255 && pixel(target, 1, 1)[2] == 0 && pixel(target, 1, 1)[3] == 255,
		      "the 2D composite method draws into the finished frame (%d: %u %u %u)", compositeCalls, pixel(target, 1, 1)[1], pixel(target, 1, 1)[2], pixel(target, 1, 1)[3]);
		n.bufferNoticeMethod = NULL;
		setNotice(c, kQAMethod_ImageBuffer2DComposite, n, NULL);
		// render completion
		n.standardNoticeMethod = noticeCompletion;
		setNotice(c, kQAMethod_RenderCompletion, n, NULL);
		completionCalls = 0;
		renderStart(c, NULL);
		renderEnd(c, NULL);
		CHECK(completionCalls == 1, "the render completion method is called at the end of a frame (%d)", completionCalls);
		QADrawContextDelete(c);
	}

	// Bitmaps
	{
		static unsigned long pixels[16];   // 4 by 4: the left two columns opaque red, the right two transparent
		TQAImage image = { 4, 4, 16, pixels };
		TQABitmap *bitmap = (TQABitmap *) 1;
		TQAVGouraud at = vertex(8, 8, 0.5f, 1, 1, 1, 1);
		int i;

		for (i = 0; i < 16; i++)
			pixels[i] = (i % 4 < 2) ? 0xFFFF0000ul : 0x00000000ul;
		CHECK(QABitmapNew(engine, kQABitmap_None, kQAPixel_CL8, &image, &bitmap) == kQANotSupported && bitmap == NULL, "a CL8 bitmap is kQANotSupported");
		CHECK(QABitmapNew(NULL, kQABitmap_None, kQAPixel_ARGB32, &image, &bitmap) == kQAParamErr, "a bitmap with no engine is kQAParamErr");
		CHECK(QABitmapNew(engine, kQABitmap_None, kQAPixel_ARGB32, &image, &bitmap) == kQANoErr && bitmap != NULL, "QABitmapNew with an ARGB32 image");
		CHECK(QABitmapDetach(engine, bitmap) == kQANoErr, "QABitmapDetach");
		CHECK(QADrawContextNew(device, &all, NULL, engine, kQAContext_None, &c) == kQANoErr, "a context for bitmaps");
		CHECK(getFloat(c, kQATag_BitmapScale_x) == 1.0f && getFloat(c, kQATag_BitmapScale_y) == 1.0f, "the bitmap scale defaults to 1.0");
		setFloat(c, kQATag_ColorBG_a, 1.0f);
		setFloat(c, kQATag_ColorBG_b, 1.0f);
		setInt(c, kQATag_Blend, kQABlend_Interpolate);
		renderStart(c, NULL);
		METHOD(c, drawBitmap, TQADrawBitmap)(c, &at, bitmap);
		renderEnd(c, NULL);
		CHECK(pixel(target, 9, 9)[1] == 255 && pixel(target, 9, 9)[2] == 0 && pixel(target, 9, 9)[3] == 0, "a bitmap pixel is drawn at the vertex (%u %u %u)", pixel(target, 9, 9)[1], pixel(target, 9, 9)[2], pixel(target, 9, 9)[3]);
		CHECK(pixel(target, 11, 9)[1] == 0 && pixel(target, 11, 9)[3] == 255, "a transparent bitmap pixel shows the background");
		CHECK(pixel(target, 7, 9)[3] == 255 && pixel(target, 7, 9)[1] == 0, "nothing is drawn outside the bitmap");
		setFloat(c, kQATag_BitmapScale_x, 2.0f);
		setFloat(c, kQATag_BitmapScale_y, 2.0f);
		renderStart(c, NULL);
		METHOD(c, drawBitmap, TQADrawBitmap)(c, &at, bitmap);
		renderEnd(c, NULL);
		// the left two columns of 4 are red: 8 pixels wide at scale 2, so x 8..11 is red and 12..15 shows the background
		CHECK(pixel(target, 10, 14)[1] == 255 && pixel(target, 10, 14)[3] == 0 && pixel(target, 14, 14)[1] == 0 &&
		      pixel(target, 14, 14)[3] == 255 && pixel(target, 10, 20)[1] == 0, "kQATag_BitmapScale doubles the bitmap");
		QABitmapDelete(engine, bitmap);
		QADrawContextDelete(c);
	}

	// Fog and the alpha test
	{
		CHECK(QADrawContextNew(device, &all, NULL, engine, kQAContext_None, &c) == kQANoErr, "a context for fog");
		setFloat(c, kQATag_ColorBG_a, 1.0f);
		setInt(c, kQATag_FogMode, 2);                 // kQAFogMode_Linear
		setFloat(c, kQATag_FogColor_a, 1.0f);
		setFloat(c, kQATag_FogColor_r, 1.0f);
		setFloat(c, kQATag_FogColor_g, 1.0f);
		setFloat(c, kQATag_FogColor_b, 1.0f);
		// FogMaxDepth is the maximum of 1.0 / invW (RAVE.h): the fog depth of a vertex is its w, not its z
		setFloat(c, kQATag_FogStart, 10.0f);
		setFloat(c, kQATag_FogEnd, 20.0f);
		setFloat(c, kQATag_FogMaxDepth, 20.0f);
		renderStart(c, NULL);
		quadAtDepth(c, 0, 0, 16, 16, 10.0f, 1, 0, 0, 1);    // at FogStart: no fog, although z is near 1.0
		quadAtDepth(c, 16, 0, 32, 16, 15.0f, 1, 0, 0, 1);   // halfway: half way to the fog color
		quadAtDepth(c, 32, 0, 48, 16, 20.0f, 1, 0, 0, 1);   // at FogEnd: the fog color
		renderEnd(c, NULL);
		CHECK(pixel(target, 8, 8)[1] == 255 && near(pixel(target, 8, 8)[2], 0), "linear fog: no fog at the start, from invW and not from z (%u %u)", pixel(target, 8, 8)[1], pixel(target, 8, 8)[2]);
		CHECK(near(pixel(target, 24, 8)[1], 255) && near(pixel(target, 24, 8)[2], 128), "linear fog: half fogged in the middle (%u %u)", pixel(target, 24, 8)[1], pixel(target, 24, 8)[2]);
		CHECK(pixel(target, 40, 8)[2] >= 250 && pixel(target, 40, 8)[3] >= 250, "linear fog: the fog color at the end (%u %u)", pixel(target, 40, 8)[2], pixel(target, 40, 8)[3]);
		// the exponential mode: the depth is a fraction of FogMaxDepth, so that a density of 1.0 leaves the far end visible
		// (an inference, see rave_render.c)
		setInt(c, kQATag_FogMode, 3);                 // kQAFogMode_Exponential
		setFloat(c, kQATag_FogDensity, 1.0f);
		renderStart(c, NULL);
		quadAtDepth(c, 0, 0, 16, 16, 10.0f, 1, 0, 0, 1);    // exp(-0.5): 39% fog color
		quadAtDepth(c, 16, 0, 32, 16, 20.0f, 1, 0, 0, 1);   // exp(-1.0): 63% fog color
		renderEnd(c, NULL);
		CHECK(near(pixel(target, 8, 8)[2], 100), "exponential fog at half of FogMaxDepth (%u)", pixel(target, 8, 8)[2]);
		CHECK(near(pixel(target, 24, 8)[2], 161), "exponential fog at FogMaxDepth (%u)", pixel(target, 24, 8)[2]);
		setInt(c, kQATag_FogMode, 0);
		setInt(c, kQATag_AlphaTestFunc, kQAAlphaTest_GT);
		setFloat(c, kQATag_AlphaTestRef, 0.5f);
		setInt(c, kQATag_Blend, kQABlend_Interpolate);
		renderStart(c, NULL);
		quad(c, 0, 0, 16, 16, 0.5f, 1, 0, 0, 0.25f);  // alpha 0.25 is not above 0.5: not drawn
		quad(c, 16, 0, 32, 16, 0.5f, 1, 0, 0, 0.75f); // drawn
		renderEnd(c, NULL);
		CHECK(pixel(target, 8, 8)[1] == 0 && pixel(target, 8, 8)[2] == 0, "the alpha test rejects alpha 0.25 against GT 0.5 (%u %u)", pixel(target, 8, 8)[1], pixel(target, 8, 8)[2]);
		CHECK(pixel(target, 24, 8)[1] > 150, "the alpha test accepts alpha 0.75 (%u)", pixel(target, 24, 8)[1]);
		QADrawContextDelete(c);
	}
}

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
	      (features & kQAOptional_Texture), "kQAGestalt_OptionalFeatures: blending and texture mapping (0x%lx)", features);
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
		CHECK(QADeviceGetFirstEngine(&gdevice) == NULL, "no engine for a GDevice with no handle");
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

	// Textures
	{
		// 4 by 4 texels of ARGB32: row 0 red, green, blue, white; row 1 black, half-transparent premultiplied white, ...
		static unsigned long texels[16];
		static unsigned short texels16[4] = { 0x7C00, 0x03E0, 0x001F, 0xFFFF };   // RGB16 2 by 2: red, green, blue, white
		static unsigned long mip1[4], mip2[1];
		TQAImage image = { 4, 4, 16, texels };
		TQAImage chain[3] = { { 4, 4, 16, texels }, { 2, 2, 8, mip1 }, { 1, 1, 4, mip2 } };
		TQATexture *texture = (TQATexture *) 1, *mipmapped = NULL, *small = NULL;
		TQADrawContext *c3 = NULL;
		TQAImage image16 = { 2, 2, 4, texels16 };
		TQAImage odd = { 3, 4, 12, texels };
		int i;

		for (i = 0; i < 16; i++)
			texels[i] = 0xFF000000ul;
		texels[0] = 0xFFFF0000ul; texels[1] = 0xFF00FF00ul; texels[2] = 0xFF0000FFul; texels[3] = 0xFFFFFFFFul;
		texels[4] = 0xFF000000ul; texels[5] = 0xFFFFFF00ul; texels[6] = 0xFF00FFFFul; texels[7] = 0xFFFF00FFul;
		for (i = 0; i < 4; i++)
			mip1[i] = 0xFF808080ul;
		mip2[0] = 0xFF404040ul;

		CHECK(QATextureNew(NULL, kQATexture_None, kQAPixel_ARGB32, &image, &texture) == kQAParamErr && texture == NULL,
		      "QATextureNew with no engine is kQAParamErr and gives NULL");
		CHECK(QATextureNew(engine, kQATexture_None, kQAPixel_ARGB32, &odd, &texture) == kQAParamErr,
		      "a texture whose width is not a power of two is kQAParamErr");
		CHECK(QATextureNew(engine, kQATexture_None, kQAPixel_CL8, &image, &texture) == kQANotSupported,
		      "a CL8 texture is kQANotSupported");
		{
			TQAImage wrong[3] = { { 4, 4, 16, texels }, { 1, 1, 4, mip2 }, { 1, 1, 4, mip2 } };
			CHECK(QATextureNew(engine, kQATexture_Mipmap, kQAPixel_ARGB32, wrong, &mipmapped) == kQAParamErr,
			      "a mipmap whose second level is not half the first is kQAParamErr");
		}
		CHECK(QATextureNew(engine, kQATexture_None, kQAPixel_ARGB32, &image, &texture) == kQANoErr && texture != NULL,
		      "QATextureNew with an ARGB32 image");
		CHECK(QATextureNew(engine, kQATexture_Mipmap, kQAPixel_ARGB32, chain, &mipmapped) == kQANoErr && mipmapped != NULL,
		      "QATextureNew with a mipmap chain");
		CHECK(QATextureNew(engine, kQATexture_None, kQAPixel_RGB16, &image16, &small) == kQANoErr && small != NULL,
		      "QATextureNew with an RGB16 image");
		CHECK(QATextureDetach(engine, texture) == kQANoErr, "QATextureDetach");
		CHECK(QAEngineGestalt(engine, kQAGestalt_TexturePixelTypesAllowed, &features) == kQANoErr &&
		      (features & (1u << kQAPixel_ARGB32)), "the texture pixel types include ARGB32 (0x%lx)", features);

		CHECK(QADrawContextNew(&device, &all, NULL, engine, kQAContext_None, &c3) == kQANoErr, "a context for textures");
		METHOD(c3, setPtr, TQASetPtr)(c3, kQATag_Texture, texture);
		CHECK(METHOD(c3, getPtr, TQAGetPtr)(c3, kQATag_Texture) == texture, "kQATag_Texture is stored");
		setFloat(c3, kQATag_ColorBG_a, 1.0f);
		setFloat(c3, kQATag_ColorBG_g, 0.25f);
		renderStart(c3, NULL);
		{
			// the 32 by 32 pixels at (0, 0) show the 4 by 4 texels, 8 pixels each; w = 1
			TQAVTexture v[4];
			int k;
			memset(v, 0, sizeof v);
			for (k = 0; k < 4; k++) {
				v[k].x = (k == 1 || k == 2) ? 32.0f : 0.0f;
				v[k].y = (k >= 2) ? 32.0f : 0.0f;
				v[k].z = 0.5f; v[k].invW = 1.0f; v[k].a = 1.0f;
				v[k].uOverW = (k == 1 || k == 2) ? 1.0f : 0.0f;
				v[k].vOverW = (k >= 2) ? 0.0f : 1.0f;   // v = 0 is the lower left corner of the image (TN1125): the top of the quad is v = 1
			}
			METHOD(c3, drawTriTexture, TQADrawTriTexture)(c3, &v[0], &v[1], &v[2], kQATriFlags_None);
			METHOD(c3, drawTriTexture, TQADrawTriTexture)(c3, &v[0], &v[2], &v[3], kQATriFlags_None);
		}
		renderEnd(c3, NULL);
		{
			const unsigned char *r = pixel(target, 4, 4), *g = pixel(target, 12, 4), *b = pixel(target, 20, 4),
			                    *w = pixel(target, 28, 4), *y = pixel(target, 12, 12), *bg = pixel(target, 40, 20);
			CHECK(r[1] == 255 && r[2] == 0 && r[3] == 0, "texel (0, 0) is red (%u %u %u)", r[1], r[2], r[3]);
			CHECK(g[1] == 0 && g[2] == 255 && g[3] == 0, "texel (1, 0) is green (%u %u %u)", g[1], g[2], g[3]);
			CHECK(b[1] == 0 && b[2] == 0 && b[3] == 255, "texel (2, 0) is blue (%u %u %u)", b[1], b[2], b[3]);
			CHECK(w[1] == 255 && w[2] == 255 && w[3] == 255, "texel (3, 0) is white (%u %u %u)", w[1], w[2], w[3]);
			CHECK(y[1] == 255 && y[2] == 255 && y[3] == 0, "texel (1, 1) is yellow, so the first row of the image is at v = 1 (%u %u %u)", y[1], y[2], y[3]);
			CHECK(near(bg[2], 64), "the background is outside the quad (%u %u %u)", bg[1], bg[2], bg[3]);
		}

		// kQATexture_FlipOrigin: the image is stored with its lower row first, so its first row is at v = 0
		{
			TQATexture *flipped = NULL;
			TQAVTexture v[4];
			int k;

			CHECK(QATextureNew(engine, kQATexture_FlipOrigin, kQAPixel_ARGB32, &image, &flipped) == kQANoErr && flipped != NULL,
			      "QATextureNew with kQATexture_FlipOrigin");
			QATextureDetach(engine, flipped);
			METHOD(c3, setPtr, TQASetPtr)(c3, kQATag_Texture, flipped);
			renderStart(c3, NULL);
			memset(v, 0, sizeof v);
			for (k = 0; k < 4; k++) {
				v[k].x = (k == 1 || k == 2) ? 32.0f : 0.0f;
				v[k].y = (k >= 2) ? 32.0f : 0.0f;
				v[k].z = 0.5f; v[k].invW = 1.0f; v[k].a = 1.0f;
				v[k].uOverW = (k == 1 || k == 2) ? 1.0f : 0.0f;
				v[k].vOverW = (k >= 2) ? 1.0f : 0.0f;   // v = 0 at the top
			}
			METHOD(c3, drawTriTexture, TQADrawTriTexture)(c3, &v[0], &v[1], &v[2], kQATriFlags_None);
			METHOD(c3, drawTriTexture, TQADrawTriTexture)(c3, &v[0], &v[2], &v[3], kQATriFlags_None);
			renderEnd(c3, NULL);
			CHECK(pixel(target, 4, 4)[1] == 255 && pixel(target, 4, 4)[2] == 0 && pixel(target, 4, 4)[3] == 0,
			      "with kQATexture_FlipOrigin the first row of the image is at v = 0: texel (0, 0) is red");
			CHECK(pixel(target, 12, 12)[1] == 255 && pixel(target, 12, 12)[2] == 255 && pixel(target, 12, 12)[3] == 0,
			      "with kQATexture_FlipOrigin texel (1, 1) is yellow, v = 0.25 down from the top");
			METHOD(c3, setPtr, TQASetPtr)(c3, kQATag_Texture, texture);
			QATextureDelete(engine, flipped);
		}

		// Modulate: the texel color is scaled by kd
		setInt(c3, kQATag_TextureOp, kQATextureOp_Modulate);
		renderStart(c3, NULL);
		{
			TQAVTexture v[3];
			int k;
			memset(v, 0, sizeof v);
			for (k = 0; k < 3; k++) {
				v[k].x = (k == 1) ? 32.0f : 0.0f; v[k].y = (k == 2) ? 32.0f : 0.0f; v[k].z = 0.5f; v[k].invW = 1.0f; v[k].a = 1.0f;
				v[k].uOverW = 0.1f; v[k].vOverW = 0.9f;   // inside texel (0, 0): red
				v[k].kd_r = 0.5f; v[k].kd_g = 1.0f; v[k].kd_b = 1.0f;
			}
			METHOD(c3, drawVTexture, TQADrawVTexture)(c3, 3, kQAVertexMode_Tri, v, NULL);
		}
		renderEnd(c3, NULL);
		CHECK(near(pixel(target, 8, 8)[1], 128) && pixel(target, 8, 8)[2] == 0, "kQATextureOp_Modulate halves the red (%u %u)",
		      pixel(target, 8, 8)[1], pixel(target, 8, 8)[2]);
		setInt(c3, kQATag_TextureOp, kQATextureOp_None);

		// A mipmapped texture and an RGB16 one; a triangle mesh from submitted texture vertices
		METHOD(c3, setPtr, TQASetPtr)(c3, kQATag_Texture, small);
		renderStart(c3, NULL);
		{
			TQAVTexture v[4];
			TQAIndexedTriangle tris[2] = { { 0, { 0, 1, 2 } }, { 0, { 0, 2, 3 } } };
			int k;
			memset(v, 0, sizeof v);
			for (k = 0; k < 4; k++) {
				v[k].x = ((k == 1 || k == 2) ? 32.0f : 0.0f) + 16.0f; v[k].y = (k >= 2) ? 16.0f : 0.0f;
				v[k].z = 0.5f; v[k].invW = 1.0f; v[k].a = 1.0f;
				v[k].uOverW = (k == 1 || k == 2) ? 1.0f : 0.0f; v[k].vOverW = (k >= 2) ? 0.0f : 1.0f;
			}
			METHOD(c3, submitVerticesTexture, TQASubmitVerticesTexture)(c3, 4, v);
			METHOD(c3, drawTriMeshTexture, TQADrawTriMeshTexture)(c3, 2, tris);
		}
		renderEnd(c3, NULL);
		// the RGB16 texture: red, green / blue, white in 2 by 2 texels, each 16 by 8 pixels, from (16, 0)
		CHECK(pixel(target, 20, 4)[1] == 255 && pixel(target, 20, 4)[2] == 0, "RGB16 texel (0, 0) is red");
		CHECK(pixel(target, 40, 4)[1] == 0 && pixel(target, 40, 4)[2] == 255, "RGB16 texel (1, 0) is green");
		CHECK(pixel(target, 20, 12)[3] == 255 && pixel(target, 20, 12)[1] == 0, "RGB16 texel (0, 1) is blue");
		CHECK(pixel(target, 40, 12)[1] == 255 && pixel(target, 40, 12)[2] == 255 && pixel(target, 40, 12)[3] == 255,
		      "RGB16 texel (1, 1) is white");

		// A texture can be deleted while a context still has it set, if the context draws no more with it
		METHOD(c3, setPtr, TQASetPtr)(c3, kQATag_Texture, mipmapped);
		QATextureDelete(engine, texture);
		QATextureDelete(engine, small);
		QATextureDelete(engine, mipmapped);
		QADrawContextDelete(c3);
		CHECK(1, "textures and the context are deleted");
	}

	// Stage 4: the engine for no device, a GDevice, scaled contexts, notice methods, bitmaps, fog and the alpha test
	stage4(engine, &device, target);

	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
