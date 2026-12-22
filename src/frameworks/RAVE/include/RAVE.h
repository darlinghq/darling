/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-only */
/*
 * The public interface of QuickDraw 3D RAVE (Renderer Acceleration Virtual Engine), the classic Mac OS 3D
 * rasterization API, as 32-bit PowerPC programs are built against it. The names, values and layouts are the
 * public contract: programs are compiled against them (a draw context's method table is called through the
 * QA* macros). The documentation is "Inside Macintosh: QuickDraw 3D RAVE" (Apple, 1996) and the RAVE.h of
 * the QuickDraw 3D SDK; this file is written for Darling, not copied.
 *
 * Only the Mac OS device types are declared: a memory device and a GDevice.
 */
#ifndef DARLING_RAVE_H
#define DARLING_RAVE_H

#ifdef __cplusplus
extern "C" {
#endif

#pragma options align=power

/* ---- Pixel formats, devices, clips ------------------------------------------------------------------------ */

typedef enum TQAImagePixelType {
	kQAPixel_Alpha1 = 0,
	kQAPixel_RGB16 = 1,          /* x:1 r:5 g:5 b:5 */
	kQAPixel_ARGB16 = 2,         /* a:1 r:5 g:5 b:5 */
	kQAPixel_RGB32 = 3,
	kQAPixel_ARGB32 = 4,
	kQAPixel_CL4 = 5,
	kQAPixel_CL8 = 6,
	kQAPixel_RGB16_565 = 7,
	kQAPixel_RGB24 = 8,
	kQAPixel_RGB8_332 = 9,
	kQAPixel_ARGB16_4444 = 10,
	kQAPixel_ACL16_88 = 11,
	kQAPixel_I8 = 12,
	kQAPixel_AI16_88 = 13,
	kQAPixel_YUVS = 14,
	kQAPixel_YUVU = 15,
	kQAPixel_YVYU422 = 16,
	kQAPixel_UYVY422 = 17
} TQAImagePixelType;

typedef enum TQAColorTableType {
	kQAColorTable_CL8_RGB32 = 0,
	kQAColorTable_CL4_RGB32 = 1
} TQAColorTableType;

typedef enum TQADeviceType {
	kQADeviceMemory = 0,
	kQADeviceGDevice = 1,
	kQADeviceWin32DC = 2,
	kQADeviceDDSurface = 3
} TQADeviceType;

typedef struct TQADeviceMemory {
	long rowBytes;
	TQAImagePixelType pixelType;
	long width;
	long height;
	void *baseAddr;
} TQADeviceMemory;

typedef struct TQADeviceOffscreen {
	TQAImagePixelType pixelType;
} TQADeviceOffscreen;

typedef enum TQAClipType {
	kQAClipRgn = 0,
	kQAClipWin32Rgn = 1
} TQAClipType;

typedef struct TQARect {
	long left;
	long right;
	long top;
	long bottom;
} TQARect;

/* The Mac OS device is a GDHandle; the engine does not look into it, so it is declared opaque here */
typedef union TQAPlatformDevice {
	TQADeviceMemory memoryDevice;
	void **gDevice;
} TQAPlatformDevice;

typedef union TQAPlatformClip {
	void **clipRgn;
} TQAPlatformClip;

typedef struct TQADevice {
	TQADeviceType deviceType;
	TQAPlatformDevice device;
} TQADevice;

typedef struct TQAClip {
	TQAClipType clipType;
	TQAPlatformClip clip;
} TQAClip;

/* ---- Opaque and simple types ------------------------------------------------------------------------------- */

typedef struct TQAEngine TQAEngine;
typedef struct TQATexture TQATexture;
typedef struct TQABitmap TQABitmap;
typedef struct TQADrawPrivate TQADrawPrivate;
typedef struct TQAColorTable TQAColorTable;

typedef struct TQAIndexedTriangle {
	unsigned long triangleFlags;
	unsigned long vertices[3];
} TQAIndexedTriangle;

typedef struct TQAImage {
	long width;
	long height;
	long rowBytes;
	void *pixmap;
} TQAImage;

typedef TQADeviceMemory TQAPixelBuffer;

typedef struct TQAZBuffer {
	long width;
	long height;
	long rowBytes;
	void *zbuffer;
	long zDepth;
	long isBigEndian;
} TQAZBuffer;

typedef enum TQAError {
	kQANoErr = 0,
	kQAError = 1,
	kQAOutOfMemory = 2,
	kQANotSupported = 3,
	kQAOutOfDate = 4,
	kQAParamErr = 5,
	kQAGestaltUnknown = 6,
	kQADisplayModeUnsupported = 7,
	kQAOutOfVideoMemory = 8
} TQAError;

typedef unsigned char TQABoolean;

/* ---- Vertices ---------------------------------------------------------------------------------------------- */

typedef struct TQAVGouraud {
	float x, y, z, invW;
	float r, g, b, a;
} TQAVGouraud;

typedef struct TQAVTexture {
	float x, y, z, invW;
	float r, g, b, a;
	float uOverW, vOverW;
	float kd_r, kd_g, kd_b;
	float ks_r, ks_g, ks_b;
} TQAVTexture;

typedef struct TQAVMultiTexture {
	float invW, uOverW, vOverW;
} TQAVMultiTexture;

/* ---- State variable tags ------------------------------------------------------------------------------------ */

typedef enum TQATagInt {
	kQATag_ZFunction = 0,
	kQATag_Antialias = 8,
	kQATag_Blend = 9,
	kQATag_PerspectiveZ = 10,
	kQATag_TextureFilter = 11,
	kQATag_TextureOp = 12,
	kQATag_CSGTag = 14,
	kQATag_CSGEquation = 15,
	kQATag_BufferComposite = 16,
	kQATag_FogMode = 17,
	kQATag_ChannelMask = 27,
	kQATag_ZBufferMask = 28,
	kQATag_ZSortedHint = 29,
	kQATag_ChromakeyEnable = 30,
	kQATag_AlphaTestFunc = 31,
	kQATag_DontSwap = 32,
	kQATag_MultiTextureEnable = 33,
	kQATag_MultiTextureCurrent = 34,
	kQATag_MultiTextureOp = 35,
	kQATag_MultiTextureFilter = 36,
	kQATag_MultiTextureWrapU = 37,
	kQATag_MultiTextureWrapV = 38,
	kQATag_MultiTextureMagFilter = 39,
	kQATag_MultiTextureMinFilter = 40,
	kQATag_BitmapFilter = 54,
	kQATag_DrawContextFilter = 55,
	kQATagGL_DrawBuffer = 100,
	kQATagGL_TextureWrapU = 101,
	kQATagGL_TextureWrapV = 102,
	kQATagGL_TextureMagFilter = 103,
	kQATagGL_TextureMinFilter = 104,
	kQATagGL_ScissorXMin = 105,
	kQATagGL_ScissorYMin = 106,
	kQATagGL_ScissorXMax = 107,
	kQATagGL_ScissorYMax = 108,
	kQATagGL_BlendSrc = 109,
	kQATagGL_BlendDst = 110,
	kQATagGL_LinePattern = 111,
	kQATagGL_AreaPattern0 = 117,
	kQATagGL_AreaPattern31 = 148,
	kQATagGL_LinePatternFactor = 149,
	kQATag_EngineSpecific_Minimum = 1000
} TQATagInt;

typedef enum TQATagPtr {
	kQATag_Texture = 13,
	kQATag_MultiTexture = 26
} TQATagPtr;

typedef enum TQATagFloat {
	kQATag_ColorBG_a = 1,
	kQATag_ColorBG_r = 2,
	kQATag_ColorBG_g = 3,
	kQATag_ColorBG_b = 4,
	kQATag_Width = 5,
	kQATag_ZMinOffset = 6,
	kQATag_ZMinScale = 7,
	kQATag_FogColor_a = 18,
	kQATag_FogColor_r = 19,
	kQATag_FogColor_g = 20,
	kQATag_FogColor_b = 21,
	kQATag_FogStart = 22,
	kQATag_FogEnd = 23,
	kQATag_FogDensity = 24,
	kQATag_FogMaxDepth = 25,
	kQATag_MipmapBias = 41,
	kQATag_MultiTextureMipmapBias = 42,
	kQATag_Chromakey_r = 43,
	kQATag_Chromakey_g = 44,
	kQATag_Chromakey_b = 45,
	kQATag_AlphaTestRef = 46,
	kQATag_MultiTextureBorder_a = 47,
	kQATag_MultiTextureBorder_r = 48,
	kQATag_MultiTextureBorder_g = 49,
	kQATag_MultiTextureBorder_b = 50,
	kQATag_MultiTextureFactor = 51,
	kQATag_BitmapScale_x = 52,
	kQATag_BitmapScale_y = 53,
	kQATag_MultiTextureEnvColor_a = 56,
	kQATag_MultiTextureEnvColor_r = 57,
	kQATag_MultiTextureEnvColor_g = 58,
	kQATag_MultiTextureEnvColor_b = 59,
	kQATagGL_DepthBG = 112,
	kQATagGL_TextureBorder_a = 113,
	kQATagGL_TextureBorder_r = 114,
	kQATagGL_TextureBorder_g = 115,
	kQATagGL_TextureBorder_b = 116,
	kQATagGL_TextureEnvColor_a = 150,
	kQATagGL_TextureEnvColor_r = 151,
	kQATagGL_TextureEnvColor_g = 152,
	kQATagGL_TextureEnvColor_b = 153
} TQATagFloat;

/* Values of the state variables */
enum { kQAZFunction_None, kQAZFunction_LT, kQAZFunction_EQ, kQAZFunction_LE, kQAZFunction_GT, kQAZFunction_NE,
	kQAZFunction_GE, kQAZFunction_True, kQAZFunction_False };
#define kQAMaxWidth 128.0
enum { kQAAntiAlias_Off, kQAAntiAlias_Fast, kQAAntiAlias_Mid, kQAAntiAlias_Best };
enum { kQABlend_PreMultiply, kQABlend_Interpolate, kQABlend_OpenGL };
enum { kQABufferComposite_None, kQABufferComposite_PreMultiply, kQABufferComposite_Interpolate };
enum { kQAPerspectiveZ_Off, kQAPerspectiveZ_On };
enum { kQATextureFilter_Fast, kQATextureFilter_Mid, kQATextureFilter_Best };
enum { kQATextureOp_None = 0, kQATextureOp_Modulate = 1, kQATextureOp_Highlight = 2, kQATextureOp_Decal = 4,
	kQATextureOp_Shrink = 8, kQATextureOp_Blend = 16 };
enum { kQAChannelMask_r = 1, kQAChannelMask_g = 2, kQAChannelMask_b = 4, kQAChannelMask_a = 8 };
enum { kQAZBufferMask_Disable, kQAZBufferMask_Enable };
enum { kQAAlphaTest_None, kQAAlphaTest_LT, kQAAlphaTest_EQ, kQAAlphaTest_LE, kQAAlphaTest_GT, kQAAlphaTest_NE,
	kQAAlphaTest_GE, kQAAlphaTest_True };

/* ---- Function parameters ------------------------------------------------------------------------------------ */

typedef enum TQAVertexMode {
	kQAVertexMode_Point = 0,
	kQAVertexMode_Line = 1,
	kQAVertexMode_Polyline = 2,
	kQAVertexMode_Tri = 3,
	kQAVertexMode_Strip = 4,
	kQAVertexMode_Fan = 5,
	kQAVertexMode_NumModes = 6
} TQAVertexMode;

typedef enum TQAGestaltSelector {
	kQAGestalt_OptionalFeatures = 0,
	kQAGestalt_FastFeatures = 1,
	kQAGestalt_VendorID = 2,
	kQAGestalt_EngineID = 3,
	kQAGestalt_Revision = 4,
	kQAGestalt_ASCIINameLength = 5,
	kQAGestalt_ASCIIName = 6,
	kQAGestalt_TextureMemory = 7,
	kQAGestalt_FastTextureMemory = 8,
	kQAGestalt_DrawContextPixelTypesAllowed = 9,
	kQAGestalt_DrawContextPixelTypesPreferred = 10,
	kQAGestalt_TexturePixelTypesAllowed = 11,
	kQAGestalt_TexturePixelTypesPreferred = 12,
	kQAGestalt_BitmapPixelTypesAllowed = 13,
	kQAGestalt_BitmapPixelTypesPreferred = 14,
	kQAGestalt_OptionalFeatures2 = 15,
	kQAGestalt_MultiTextureMax = 16,
	kQAGestalt_NumSelectors = 17,
	kQAGestalt_EngineSpecific_Minimum = 1000
} TQAGestaltSelector;

typedef enum TQAMethodSelector {
	kQAMethod_RenderCompletion = 0,
	kQAMethod_DisplayModeChanged = 1,
	kQAMethod_ReloadTextures = 2,
	kQAMethod_ImageBufferInitialize = 3,
	kQAMethod_ImageBuffer2DComposite = 4,
	kQAMethod_NumSelectors = 5
} TQAMethodSelector;

enum { kQATriFlags_None = 0, kQATriFlags_Backfacing = 1 };

enum { kQATexture_None = 0, kQATexture_Lock = 1 << 0, kQATexture_Mipmap = 1 << 1, kQATexture_NoCompression = 1 << 2,
	kQATexture_HighCompression = 1 << 3, kQATexture_NonRelocatable = 1 << 4, kQATexture_NoCopy = 1 << 5,
	kQATexture_FlipOrigin = 1 << 6 };
enum { kQABitmap_None = 0, kQABitmap_Lock = 1 << 1, kQABitmap_NoCompression = 1 << 2,
	kQABitmap_HighCompression = 1 << 3, kQABitmap_NonRelocatable = 1 << 4, kQABitmap_NoCopy = 1 << 5,
	kQABitmap_FlipOrigin = 1 << 6 };
#define QACalculatePriorityBits(priority) (((unsigned long)(priority)) << 28)

enum { kQAContext_None = 0, kQAContext_NoZBuffer = 1 << 0, kQAContext_DeepZ = 1 << 1,
	kQAContext_DoubleBuffer = 1 << 2, kQAContext_Cache = 1 << 3, kQAContext_NoDither = 1 << 4,
	kQAContext_Scale = 1 << 5, kQAContext_NonRelocatable = 1 << 6 };

enum { kQAOptional_None = 0, kQAOptional_DeepZ = 1 << 0, kQAOptional_Texture = 1 << 1, kQAOptional_TextureHQ = 1 << 2,
	kQAOptional_TextureColor = 1 << 3, kQAOptional_Blend = 1 << 4, kQAOptional_BlendAlpha = 1 << 5,
	kQAOptional_Antialias = 1 << 6, kQAOptional_ZSorted = 1 << 7, kQAOptional_PerspectiveZ = 1 << 8,
	kQAOptional_OpenGL = 1 << 9, kQAOptional_NoClear = 1 << 10, kQAOptional_CSG = 1 << 11,
	kQAOptional_BoundToDevice = 1 << 12, kQAOptional_CL4 = 1 << 13, kQAOptional_CL8 = 1 << 14,
	kQAOptional_BufferComposite = 1 << 15, kQAOptional_NoDither = 1 << 16, kQAOptional_FogAlpha = 1 << 17,
	kQAOptional_FogDepth = 1 << 18, kQAOptional_MultiTextures = 1 << 19, kQAOptional_MipmapBias = 1 << 20,
	kQAOptional_ChannelMask = 1 << 21, kQAOptional_ZBufferMask = 1 << 22, kQAOptional_AlphaTest = 1 << 23,
	kQAOptional_AccessTexture = 1 << 24, kQAOptional_AccessBitmap = 1 << 25, kQAOptional_AccessDrawBuffer = 1 << 26,
	kQAOptional_AccessZBuffer = 1 << 27, kQAOptional_ClearDrawBuffer = 1 << 28, kQAOptional_ClearZBuffer = 1 << 29,
	kQAOptional_OffscreenDrawContexts = 1 << 30 };

enum { kQAOptional2_None = 0, kQAOptional2_TextureDrawContexts = 1 << 1, kQAOptional2_BitmapDrawContexts = 1 << 2,
	kQAOptional2_Busy = 1 << 3, kQAOptional2_SwapBuffers = 1 << 4, kQAOptional2_Chromakey = 1 << 5,
	kQAOptional2_NonRelocatable = 1 << 6, kQAOptional2_NoCopy = 1 << 7, kQAOptional2_PriorityBits = 1 << 8,
	kQAOptional2_FlipOrigin = 1 << 9, kQAOptional2_BitmapScale = 1 << 10, kQAOptional2_DrawContextScale = 1 << 11,
	kQAOptional2_DrawContextNonRelocatable = 1 << 12 };

enum { kQAFast_None = 0, kQAFast_Line = 1 << 0, kQAFast_Gouraud = 1 << 1, kQAFast_Texture = 1 << 2,
	kQAFast_TextureHQ = 1 << 3, kQAFast_Blend = 1 << 4, kQAFast_Antialiasing = 1 << 5, kQAFast_ZSorted = 1 << 6,
	kQAFast_CL4 = 1 << 7, kQAFast_CL8 = 1 << 8, kQAFast_FogAlpha = 1 << 9, kQAFast_FogDepth = 1 << 10,
	kQAFast_MultiTextures = 1 << 11, kQAFast_BitmapScale = 1 << 12, kQAFast_DrawContextScale = 1 << 13 };

#define kQAVendor_BestChoice (-1)
#define kQAVendor_Apple 0
#define kQAEngine_AppleSW 0

enum { kQAVersion_Prerelease = 0, kQAVersion_1_0 = 1, kQAVersion_1_0_5 = 2, kQAVersion_1_5 = 3, kQAVersion_1_6 = 4 };
typedef int TQAVersion;

/* ---- The draw context and its methods ----------------------------------------------------------------------- */

typedef struct TQADrawContext TQADrawContext;

typedef void (*TQAStandardNoticeMethod)(const TQADrawContext *drawContext, void *refCon);
typedef void (*TQABufferNoticeMethod)(const TQADrawContext *drawContext, const TQADevice *buffer,
	const TQARect *dirtyRect, void *refCon);
typedef union TQANoticeMethod {
	TQAStandardNoticeMethod standardNoticeMethod;
	TQABufferNoticeMethod bufferNoticeMethod;
} TQANoticeMethod;

typedef void (*TQASetFloat)(TQADrawContext *drawContext, TQATagFloat tag, float newValue);
typedef void (*TQASetInt)(TQADrawContext *drawContext, TQATagInt tag, unsigned long newValue);
typedef void (*TQASetPtr)(TQADrawContext *drawContext, TQATagPtr tag, const void *newValue);
typedef float (*TQAGetFloat)(const TQADrawContext *drawContext, TQATagFloat tag);
typedef unsigned long (*TQAGetInt)(const TQADrawContext *drawContext, TQATagInt tag);
typedef void *(*TQAGetPtr)(const TQADrawContext *drawContext, TQATagPtr tag);
typedef void (*TQADrawPoint)(const TQADrawContext *drawContext, const TQAVGouraud *v);
typedef void (*TQADrawLine)(const TQADrawContext *drawContext, const TQAVGouraud *v0, const TQAVGouraud *v1);
typedef void (*TQADrawTriGouraud)(const TQADrawContext *drawContext, const TQAVGouraud *v0, const TQAVGouraud *v1,
	const TQAVGouraud *v2, unsigned long flags);
typedef void (*TQADrawTriTexture)(const TQADrawContext *drawContext, const TQAVTexture *v0, const TQAVTexture *v1,
	const TQAVTexture *v2, unsigned long flags);
typedef void (*TQASubmitVerticesGouraud)(const TQADrawContext *drawContext, unsigned long nVertices,
	const TQAVGouraud *vertices);
typedef void (*TQASubmitVerticesTexture)(const TQADrawContext *drawContext, unsigned long nVertices,
	const TQAVTexture *vertices);
typedef void (*TQADrawTriMeshGouraud)(const TQADrawContext *drawContext, unsigned long nTriangles,
	const TQAIndexedTriangle *triangles);
typedef void (*TQADrawTriMeshTexture)(const TQADrawContext *drawContext, unsigned long nTriangles,
	const TQAIndexedTriangle *triangles);
typedef void (*TQADrawVGouraud)(const TQADrawContext *drawContext, unsigned long nVertices,
	TQAVertexMode vertexMode, const TQAVGouraud vertices[], const unsigned long flags[]);
typedef void (*TQADrawVTexture)(const TQADrawContext *drawContext, unsigned long nVertices,
	TQAVertexMode vertexMode, const TQAVTexture vertices[], const unsigned long flags[]);
typedef void (*TQADrawBitmap)(const TQADrawContext *drawContext, const TQAVGouraud *v, TQABitmap *bitmap);
typedef void (*TQARenderStart)(const TQADrawContext *drawContext, const TQARect *dirtyRect,
	const TQADrawContext *initialContext);
typedef TQAError (*TQARenderEnd)(const TQADrawContext *drawContext, const TQARect *modifiedRect);
typedef TQAError (*TQARenderAbort)(const TQADrawContext *drawContext);
typedef TQAError (*TQAFlush)(const TQADrawContext *drawContext);
typedef TQAError (*TQASync)(const TQADrawContext *drawContext);
typedef TQAError (*TQASetNoticeMethod)(const TQADrawContext *drawContext, TQAMethodSelector method,
	TQANoticeMethod completionCallBack, void *refCon);
typedef TQAError (*TQAGetNoticeMethod)(const TQADrawContext *drawContext, TQAMethodSelector method,
	TQANoticeMethod *completionCallBack, void **refCon);
typedef void (*TQASubmitMultiTextureParams)(const TQADrawContext *drawContext, unsigned long nParams,
	const TQAVMultiTexture *params);
typedef TQAError (*TQAAccessDrawBuffer)(const TQADrawContext *drawContext, TQAPixelBuffer *buffer);
typedef TQAError (*TQAAccessDrawBufferEnd)(const TQADrawContext *drawContext, const TQARect *dirtyRect);
typedef TQAError (*TQAAccessZBuffer)(const TQADrawContext *drawContext, TQAZBuffer *buffer);
typedef TQAError (*TQAAccessZBufferEnd)(const TQADrawContext *drawContext, const TQARect *dirtyRect);
typedef TQAError (*TQAClearDrawBuffer)(const TQADrawContext *drawContext, const TQARect *rect,
	const TQADrawContext *initialContext);
typedef TQAError (*TQAClearZBuffer)(const TQADrawContext *drawContext, const TQARect *rect,
	const TQADrawContext *initialContext);
typedef TQAError (*TQATextureNewFromDrawContext)(const TQADrawContext *drawContext, unsigned long flags,
	TQATexture **newTexture);
typedef TQAError (*TQABitmapNewFromDrawContext)(const TQADrawContext *drawContext, unsigned long flags,
	TQABitmap **newBitmap);
typedef TQABoolean (*TQABusy)(const TQADrawContext *drawContext);
typedef TQAError (*TQASwapBuffers)(const TQADrawContext *drawContext, const TQARect *dirtyRect);

struct TQADrawContext {
	TQADrawPrivate *drawPrivate;
	TQAVersion version;
	TQASetFloat setFloat;
	TQASetInt setInt;
	TQASetPtr setPtr;
	TQAGetFloat getFloat;
	TQAGetInt getInt;
	TQAGetPtr getPtr;
	TQADrawPoint drawPoint;
	TQADrawLine drawLine;
	TQADrawTriGouraud drawTriGouraud;
	TQADrawTriTexture drawTriTexture;
	TQADrawVGouraud drawVGouraud;
	TQADrawVTexture drawVTexture;
	TQADrawBitmap drawBitmap;
	TQARenderStart renderStart;
	TQARenderEnd renderEnd;
	TQARenderAbort renderAbort;
	TQAFlush flush;
	TQASync sync;
	TQASubmitVerticesGouraud submitVerticesGouraud;
	TQASubmitVerticesTexture submitVerticesTexture;
	TQADrawTriMeshGouraud drawTriMeshGouraud;
	TQADrawTriMeshTexture drawTriMeshTexture;
	TQASetNoticeMethod setNoticeMethod;
	TQAGetNoticeMethod getNoticeMethod;
	TQASubmitMultiTextureParams submitMultiTextureParams;
	TQAAccessDrawBuffer accessDrawBuffer;
	TQAAccessDrawBufferEnd accessDrawBufferEnd;
	TQAAccessZBuffer accessZBuffer;
	TQAAccessZBufferEnd accessZBufferEnd;
	TQAClearDrawBuffer clearDrawBuffer;
	TQAClearZBuffer clearZBuffer;
	TQATextureNewFromDrawContext textureFromContext;
	TQABitmapNewFromDrawContext bitmapFromContext;
	TQABusy busy;
	TQASwapBuffers swapBuffers;
};

/* The methods are called through these macros, as the SDK documents */
#define QASetFloat(c, tag, v) (c)->setFloat(c, tag, v)
#define QASetInt(c, tag, v) (c)->setInt(c, tag, v)
#define QASetPtr(c, tag, v) (c)->setPtr(c, tag, v)
#define QAGetFloat(c, tag) (c)->getFloat(c, tag)
#define QAGetInt(c, tag) (c)->getInt(c, tag)
#define QAGetPtr(c, tag) (c)->getPtr(c, tag)
#define QADrawPoint(c, v) (c)->drawPoint(c, v)
#define QADrawLine(c, v0, v1) (c)->drawLine(c, v0, v1)
#define QADrawTriGouraud(c, v0, v1, v2, f) (c)->drawTriGouraud(c, v0, v1, v2, f)
#define QADrawTriTexture(c, v0, v1, v2, f) (c)->drawTriTexture(c, v0, v1, v2, f)
#define QASubmitVerticesGouraud(c, n, v) (c)->submitVerticesGouraud(c, n, v)
#define QASubmitVerticesTexture(c, n, v) (c)->submitVerticesTexture(c, n, v)
#define QASubmitMultiTextureParams(c, n, p) (c)->submitMultiTextureParams(c, n, p)
#define QADrawTriMeshGouraud(c, n, t) (c)->drawTriMeshGouraud(c, n, t)
#define QADrawTriMeshTexture(c, n, t) (c)->drawTriMeshTexture(c, n, t)
#define QADrawVGouraud(c, n, m, v, f) (c)->drawVGouraud(c, n, m, v, f)
#define QADrawVTexture(c, n, m, v, f) (c)->drawVTexture(c, n, m, v, f)
#define QADrawBitmap(c, v, b) (c)->drawBitmap(c, v, b)
#define QARenderStart(c, r, i) (c)->renderStart(c, r, i)
#define QARenderEnd(c, r) (c)->renderEnd(c, r)
#define QARenderAbort(c) (c)->renderAbort(c)
#define QAFlush(c) (c)->flush(c)
#define QASync(c) (c)->sync(c)
#define QASetNoticeMethod(c, m, cb, ref) (c)->setNoticeMethod(c, m, cb, ref)
#define QAGetNoticeMethod(c, m, cb, ref) (c)->getNoticeMethod(c, m, cb, ref)
#define QAAccessDrawBuffer(c, b) (c)->accessDrawBuffer(c, b)
#define QAAccessDrawBufferEnd(c, r) (c)->accessDrawBufferEnd(c, r)
#define QAAccessZBuffer(c, b) (c)->accessZBuffer(c, b)
#define QAAccessZBufferEnd(c, r) (c)->accessZBufferEnd(c, r)
#define QAClearDrawBuffer(c, r, i) (c)->clearDrawBuffer(c, r, i)
#define QAClearZBuffer(c, r, i) (c)->clearZBuffer(c, r, i)
#define QATextureNewFromDrawContext(c, f, t) (c)->textureFromContext(c, f, t)
#define QABitmapNewFromDrawContext(c, f, b) (c)->bitmapFromContext(c, f, b)
#define QABusy(c) (c)->busy(c)
#define QASwapBuffers(c, r) (c)->swapBuffers(c, r)

/* ---- Functions the library exports -------------------------------------------------------------------------- */

TQAError QADrawContextNew(const TQADevice *device, const TQARect *rect, const TQAClip *clip, const TQAEngine *engine,
	unsigned long flags, TQADrawContext **newDrawContext);
void QADrawContextDelete(TQADrawContext *drawContext);
TQAError QAColorTableNew(const TQAEngine *engine, TQAColorTableType tableType, void *pixelData,
	long transparentIndexFlag, TQAColorTable **newTable);
void QAColorTableDelete(const TQAEngine *engine, TQAColorTable *colorTable);
TQAError QATextureNew(const TQAEngine *engine, unsigned long flags, TQAImagePixelType pixelType,
	const TQAImage images[], TQATexture **newTexture);
TQAError QATextureDetach(const TQAEngine *engine, TQATexture *texture);
void QATextureDelete(const TQAEngine *engine, TQATexture *texture);
TQAError QATextureBindColorTable(const TQAEngine *engine, TQATexture *texture, TQAColorTable *colorTable);
TQAError QABitmapNew(const TQAEngine *engine, unsigned long flags, TQAImagePixelType pixelType,
	const TQAImage *image, TQABitmap **newBitmap);
TQAError QABitmapDetach(const TQAEngine *engine, TQABitmap *bitmap);
void QABitmapDelete(const TQAEngine *engine, TQABitmap *bitmap);
TQAError QABitmapBindColorTable(const TQAEngine *engine, TQABitmap *bitmap, TQAColorTable *colorTable);
TQAEngine *QADeviceGetFirstEngine(const TQADevice *device);
TQAEngine *QADeviceGetNextEngine(const TQADevice *device, const TQAEngine *currentEngine);
TQAError QAEngineCheckDevice(const TQAEngine *engine, const TQADevice *device);
TQAError QAEngineGestalt(const TQAEngine *engine, TQAGestaltSelector selector, void *response);
TQAError QAEngineEnable(long vendorID, long engineID);
TQAError QAEngineDisable(long vendorID, long engineID);
TQAError QAAccessTexture(const TQAEngine *engine, TQATexture *texture, long mipmapLevel, long flags,
	TQAPixelBuffer *buffer);
TQAError QAAccessTextureEnd(const TQAEngine *engine, TQATexture *texture, const TQARect *dirtyRect);
TQAError QAAccessBitmap(const TQAEngine *engine, TQABitmap *bitmap, long flags, TQAPixelBuffer *buffer);
TQAError QAAccessBitmapEnd(const TQAEngine *engine, TQABitmap *bitmap, const TQARect *dirtyRect);

#pragma options align=reset

#ifdef __cplusplus
}
#endif

#endif
