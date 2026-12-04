// Copyright (C) 2026 Lubos Dolezel
//
// A mipmap chain whose first levels are compressed (DXT3) and whose last levels are uncompressed is complete: a
// texture with such a chain is sampled with its texels, as the chains of all one kind are. Expected values observed on
// macOS 10.14.4 (Apple Software Renderer). Renders a quad into a framebuffer object, so no window is needed: the
// texels are green, the colour of the quad red, and an incomplete texture (not sampled) gives red.
#define GL_GLEXT_PROTOTYPES 1
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static void dxt3Green(unsigned char *p, size_t blocks) {
	for (size_t i = 0; i < blocks; i++, p += 16) { memset(p, 0xff, 8); p[8] = 0xe0; p[9] = 0x07; p[10] = 0xe0; p[11] = 0x07; memset(p + 12, 0, 4); }
}
static int g_failures;

static void run(const char *tag, int compressedLevels, int totalLevels, int w, int h) {
	GLuint tex, fbo, color; unsigned char px[4]; int i;
	glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
	for (i = 0; i < totalLevels; i++) {
		int lw = w >> i, lh = h >> i; if (lw < 1) lw = 1; if (lh < 1) lh = 1;
		if (i < compressedLevels) {
			size_t blocks = (size_t) ((lw + 3) / 4) * ((lh + 3) / 4); unsigned char *d = malloc(blocks * 16); dxt3Green(d, blocks);
			glCompressedTexImage2D(GL_TEXTURE_2D, i, GL_COMPRESSED_RGBA_S3TC_DXT3_EXT, lw, lh, 0, (GLsizei) (blocks * 16), d); free(d);
		} else {
			unsigned char *d = malloc((size_t) lw * lh * 4); for (int k = 0; k < lw * lh; k++) { d[k*4] = 0; d[k*4+1] = 255; d[k*4+2] = 0; d[k*4+3] = 255; }
			glTexImage2D(GL_TEXTURE_2D, i, GL_RGBA, lw, lh, 0, GL_RGBA, GL_UNSIGNED_BYTE, d); free(d);
		}
	}
	GLenum e = glGetError();
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
	glGenFramebuffersEXT(1, &fbo); glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, fbo);
	glGenTextures(1, &color); glBindTexture(GL_TEXTURE_2D, color);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 16, 16, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, color, 0);
	GLenum fs = glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT);
	glViewport(0, 0, 16, 16); glMatrixMode(GL_PROJECTION); glLoadIdentity(); glMatrixMode(GL_MODELVIEW); glLoadIdentity();
	glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
	glBindTexture(GL_TEXTURE_2D, tex); glEnable(GL_TEXTURE_2D); glColor3f(1, 0, 0);
	glBegin(GL_QUADS); glTexCoord2f(0, 0); glVertex2f(-1, -1); glTexCoord2f(1, 0); glVertex2f(1, -1); glTexCoord2f(1, 1); glVertex2f(1, 1); glTexCoord2f(0, 1); glVertex2f(-1, 1); glEnd();
	glReadPixels(8, 8, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
	if (e != GL_NO_ERROR || fs != GL_FRAMEBUFFER_COMPLETE_EXT || !(px[1] > 200 && px[0] < 50)) {
		printf("FAIL %s: compressed levels %d of %d (%dx%d): glError 0x%x, fbo status 0x%x, pixel %02x%02x%02x%02x\n", tag, compressedLevels, totalLevels, w, h, e, fs, px[0], px[1], px[2], px[3]);
		g_failures++;
	}
	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, 0);
}
int main(void) {
	CGLPixelFormatAttribute attrs[] = { kCGLPFAColorSize, (CGLPixelFormatAttribute) 24, (CGLPixelFormatAttribute) 0 };
	CGLPixelFormatObj pf; GLint n; CGLContextObj ctx;
	CGLError e = CGLChoosePixelFormat(attrs, &pf, &n);
	if (e == kCGLNoError)
		e = CGLCreateContext(pf, NULL, &ctx);
	if (e == kCGLNoError)
		e = CGLSetCurrentContext(ctx);
	if (e != kCGLNoError) {
		printf("SKIP no OpenGL context (%d)\n", e);
		return 0;
	}
	run("all uncompressed", 0, 8, 128, 64);
	run("all compressed", 8, 8, 128, 64);
	run("compressed down to 8x4 then RGBA", 5, 8, 128, 64);
	run("compressed down to 16x8 then RGBA", 4, 8, 128, 64);
	if (g_failures) {
		printf("FAILED %d checks\n", g_failures);
		return 1;
	}
	printf("PASS opengl_mixed_mipmap_chain\n");
	return 0;
}
