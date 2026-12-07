// Copyright (C) 2026 Lubos Dolezel
//
// GL_APPLE_vertex_array_object: array objects made with glGenVertexArraysAPPLE record the vertex arrays set while they
// are bound, and binding one draws its own arrays. Expected values observed on macOS 10.14.4 (Apple Software Renderer).
// Draws into a framebuffer object, so no window is needed.
#define GL_GLEXT_PROTOTYPES 1
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdio.h>
static const float left[]  = { -1,-1, -0.1f,-1, -1, 1,   -0.1f,-1, -0.1f, 1, -1, 1 };
static const float right[] = {  0.1f,-1, 1,-1, 0.1f, 1,   1,-1, 1, 1, 0.1f, 1 };
int main(void) {
	CGLPixelFormatAttribute attrs[] = { kCGLPFAColorSize, (CGLPixelFormatAttribute) 24, (CGLPixelFormatAttribute) 0 };
	CGLPixelFormatObj pf; GLint n; CGLContextObj ctx;
	if (CGLChoosePixelFormat(attrs, &pf, &n) || CGLCreateContext(pf, NULL, &ctx) || CGLSetCurrentContext(ctx)) { printf("SKIP no OpenGL context\n"); return 0; }
	GLuint a = 77, b = 77; glGenVertexArraysAPPLE(1, &a); glGenVertexArraysAPPLE(1, &b);
	int failures = 0;
	if (!(a != 0 && b != 0 && a != 77 && b != 77 && a != b && !glIsVertexArrayAPPLE(a) && glGetError() == GL_NO_ERROR)) { printf("FAIL array object names %u %u\n", a, b); failures++; }
	glBindVertexArrayAPPLE(a); glEnableClientState(GL_VERTEX_ARRAY); glVertexPointer(2, GL_FLOAT, 0, left);
	glBindVertexArrayAPPLE(b); glEnableClientState(GL_VERTEX_ARRAY); glVertexPointer(2, GL_FLOAT, 0, right);
	if (!glIsVertexArrayAPPLE(a) || !glIsVertexArrayAPPLE(b)) { printf("FAIL bound array objects do not exist\n"); failures++; }
	GLuint fbo, tex; glGenFramebuffersEXT(1, &fbo); glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, fbo); glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 16, 16, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, tex, 0);
	glViewport(0, 0, 16, 16); glMatrixMode(GL_PROJECTION); glLoadIdentity(); glMatrixMode(GL_MODELVIEW); glLoadIdentity();
	glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
	glBindVertexArrayAPPLE(a); glColor3f(1, 0, 0); glDrawArrays(GL_TRIANGLES, 0, 6);
	glBindVertexArrayAPPLE(b); glColor3f(0, 1, 0); glDrawArrays(GL_TRIANGLES, 0, 6);
	unsigned char l[4], r[4]; glReadPixels(3, 8, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, l); glReadPixels(12, 8, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, r);
	if (!(l[0] > 200 && l[1] < 50 && r[1] > 200 && r[0] < 50 && glGetError() == GL_NO_ERROR)) {
		printf("FAIL left pixel %02x%02x%02x, right pixel %02x%02x%02x\n", l[0], l[1], l[2], r[0], r[1], r[2]);
		failures++;
	}
	glDeleteVertexArraysAPPLE(1, &a);
	if (glIsVertexArrayAPPLE(a)) { printf("FAIL deleted array object still exists\n"); failures++; }
	printf(failures ? "FAILED %d checks\n" : "PASS opengl_apple_vertex_array_object\n", failures);
	return failures != 0;
}
