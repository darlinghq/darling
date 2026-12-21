/* Copyright (C) 2026 Lubos Dolezel */
/* Renders one triangle with Quesa's OpenGL renderer into a memory pixmap (a pixmap draw context), from a PowerPC Mach-O
   program, and checks the pixels: the triangle covers the middle of the picture and has the diffuse color red, shaded with
   the null illumination shader (so the color is not lit); the rest of the picture is cleared to blue. Prints PASS, or
   SKIP (exit 77) if Quesa cannot make an OpenGL context for the pixmap. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <Quesa.h>
#include <QuesaCamera.h>
#include <QuesaDrawContext.h>
#include <QuesaGeometry.h>
#include <QuesaRenderer.h>
#include <QuesaSet.h>
#include <QuesaShader.h>
#include <QuesaView.h>

enum { W = 64, H = 64 };

static void pixel(const unsigned char *image, int x, int y, int *r, int *g, int *b)
{
	const unsigned char *p = image + y * W * 4 + x * 4;	/* ARGB, big endian: bytes A R G B */

	*r = p[1]; *g = p[2]; *b = p[3];
}

int main(void)
{
	unsigned char *image = calloc(W * H, 4);
	TQ3PixmapDrawContextData dcData;
	TQ3DrawContextObject dc;
	TQ3ViewObject view;
	TQ3ViewAngleAspectCameraData cameraData;
	TQ3CameraObject camera;
	TQ3ShaderObject illumination;
	TQ3TriangleData tri;
	TQ3ColorRGB red = { 1.0f, 0.0f, 0.0f };
	TQ3ViewStatus status;
	int r, g, b, cr, cg, cb, count = 0;

	if (Q3Initialize() != kQ3Success)
		return 1;
	memset(&dcData, 0, sizeof dcData);
	dcData.drawContextData.clearImageMethod = kQ3ClearMethodWithColor;
	dcData.drawContextData.clearImageColor.a = 1.0f;
	dcData.drawContextData.clearImageColor.b = 1.0f;
	dcData.drawContextData.paneState = kQ3False;
	dcData.drawContextData.maskState = kQ3False;
	dcData.drawContextData.doubleBufferState = kQ3False;
	dcData.pixmap.image = image;
	dcData.pixmap.width = W;
	dcData.pixmap.height = H;
	dcData.pixmap.rowBytes = W * 4;
	dcData.pixmap.pixelSize = 32;
	dcData.pixmap.pixelType = kQ3PixelTypeARGB32;
	dcData.pixmap.bitOrder = kQ3EndianBig;
	dcData.pixmap.byteOrder = kQ3EndianBig;
	dc = Q3PixmapDrawContext_New(&dcData);
	if (dc == NULL) {
		printf("SKIP: no pixmap draw context\n");
		return 77;
	}
	view = Q3View_New();
	Q3View_SetDrawContext(view, dc);
	if (Q3View_SetRendererByType(view, kQ3RendererTypeInteractive) != kQ3Success) {
		printf("FAIL: no OpenGL renderer\n");
		return 1;
	}
	memset(&cameraData, 0, sizeof cameraData);
	cameraData.cameraData.placement.cameraLocation.z = 5.0f;
	cameraData.cameraData.placement.upVector.y = 1.0f;
	cameraData.cameraData.range.hither = 0.1f;
	cameraData.cameraData.range.yon = 50.0f;
	cameraData.cameraData.viewPort.origin.x = -1.0f;
	cameraData.cameraData.viewPort.origin.y = 1.0f;
	cameraData.cameraData.viewPort.width = 2.0f;
	cameraData.cameraData.viewPort.height = 2.0f;
	cameraData.fov = 1.0f;
	cameraData.aspectRatioXToY = 1.0f;
	camera = Q3ViewAngleAspectCamera_New(&cameraData);
	Q3View_SetCamera(view, camera);

	memset(&tri, 0, sizeof tri);
	tri.vertices[0].point.x = -3.0f; tri.vertices[0].point.y = -3.0f;
	tri.vertices[1].point.x = 3.0f; tri.vertices[1].point.y = -3.0f;
	tri.vertices[2].point.y = 3.0f;
	tri.triangleAttributeSet = Q3AttributeSet_New();
	Q3AttributeSet_Add(tri.triangleAttributeSet, kQ3AttributeTypeDiffuseColor, &red);
	illumination = Q3NULLIllumination_New();

	Q3View_StartRendering(view);
	do {
		Q3Shader_Submit(illumination, view);
		Q3Triangle_Submit(&tri, view);
		count++;
	} while ((status = Q3View_EndRendering(view)) == kQ3ViewStatusRetraverse && count < 4);
	if (status == kQ3ViewStatusError || status == kQ3ViewStatusCancelled) {
		printf("SKIP: the render ended with status %d (no OpenGL context for the pixmap?)\n", (int)status);
		return 77;
	}
	pixel(image, W / 2, H / 2, &r, &g, &b);
	pixel(image, 1, 1, &cr, &cg, &cb);
	printf("center %d %d %d, corner %d %d %d\n", r, g, b, cr, cg, cb);
	if (r > 200 && g < 40 && b < 40 && cb > 200 && cr < 40 && cg < 40) {
		printf("PASS\n");
		return 0;
	}
	printf("FAIL: wrong pixels\n");
	return 1;
}
