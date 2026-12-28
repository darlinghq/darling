/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// A 32-bit program that renders with the host's OpenGL through the wrapped libEGL and libGL (src/native): the data
// that pointer arguments carry in both directions, pixel transfers of multi-byte types, client-side vertex and index
// arrays (vertices, texture coordinates, generic attributes), shaders and their uniforms, a pixel pack buffer, display
// lists and the feedback and selection buffers. Every check compares with values the program writes in its own byte
// order, so the same source checks an i386 build and a big-endian ppc one (tests/ppc-hostlibs/build.sh), whose data the
// bridge converts.
//
// Built against the host's headers, as Darling's own i386 code is (tests/ppc-hostlibs/build.sh builds it for ppc):
//
//   mkdir inc; ln -s /usr/include/EGL inc/EGL; ln -s /usr/include/KHR inc/KHR; ln -s /usr/include/GL inc/GL
//   N=$DESTDIR/usr/libexec/darling/usr/lib/native   # the installed wrappers
//   clang -target i386-apple-macos10.13 -isysroot $SDK -Iinc -o i386_gl tests/mldr/i386_gl.c $N/libEGL.dylib \
//     $N/libGL.dylib
//
// Run it in Darling: it renders into a pbuffer of Mesa's surfaceless platform (no display), prints a line for each
// check and "PASS" when they all hold.

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifndef EGL_PLATFORM_SURFACELESS_MESA
#define EGL_PLATFORM_SURFACELESS_MESA 0x31DD
#endif

static int failures;

#define CHECK(cond, ...) do { \
		printf("%s: ", (cond) ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
		if (!(cond)) failures++; \
	} while (0)

#define SIZE 64

// The functions after OpenGL 1.1, as the context has them
static PFNGLGENBUFFERSPROC pglGenBuffers;
static PFNGLBINDBUFFERPROC pglBindBuffer;
static PFNGLBUFFERDATAPROC pglBufferData;
static PFNGLBUFFERSUBDATAPROC pglBufferSubData;
static PFNGLMAPBUFFERPROC pglMapBuffer;
static PFNGLUNMAPBUFFERPROC pglUnmapBuffer;
static PFNGLDELETEBUFFERSPROC pglDeleteBuffers;
static PFNGLCREATESHADERPROC pglCreateShader;
static PFNGLSHADERSOURCEPROC pglShaderSource;
static PFNGLCOMPILESHADERPROC pglCompileShader;
static PFNGLGETSHADERIVPROC pglGetShaderiv;
static PFNGLCREATEPROGRAMPROC pglCreateProgram;
static PFNGLATTACHSHADERPROC pglAttachShader;
static PFNGLLINKPROGRAMPROC pglLinkProgram;
static PFNGLGETPROGRAMIVPROC pglGetProgramiv;
static PFNGLUSEPROGRAMPROC pglUseProgram;
static PFNGLGETUNIFORMLOCATIONPROC pglGetUniformLocation;
static PFNGLUNIFORM4FVPROC pglUniform4fv;
static PFNGLGETUNIFORMFVPROC pglGetUniformfv;
static PFNGLBINDATTRIBLOCATIONPROC pglBindAttribLocation;
static PFNGLENABLEVERTEXATTRIBARRAYPROC pglEnableVertexAttribArray;
static PFNGLDISABLEVERTEXATTRIBARRAYPROC pglDisableVertexAttribArray;
static PFNGLVERTEXATTRIBPOINTERPROC pglVertexAttribPointer;

static int load_functions(void)
{
#define L(name) if ((p##name = (__typeof__(p##name))eglGetProcAddress(#name)) == NULL) return 0
	L(glGenBuffers); L(glBindBuffer); L(glBufferData); L(glBufferSubData); L(glMapBuffer); L(glUnmapBuffer); L(glDeleteBuffers);
	L(glCreateShader); L(glShaderSource); L(glCompileShader); L(glGetShaderiv); L(glCreateProgram); L(glAttachShader);
	L(glLinkProgram); L(glGetProgramiv); L(glUseProgram); L(glGetUniformLocation); L(glUniform4fv); L(glGetUniformfv);
	L(glBindAttribLocation); L(glEnableVertexAttribArray); L(glDisableVertexAttribArray); L(glVertexAttribPointer);
#undef L
	return 1;
}

static uint32_t read_rgba(int x, int y)
{
	unsigned char p[4] = { 0 };
	glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, p);
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static void queries(void)
{
	float clear[5] = { 0, 0, 0, 0, -7.0f };
	glClearColor(0.25f, 0.5f, 0.75f, 1.0f);
	glGetFloatv(GL_COLOR_CLEAR_VALUE, clear);
	CHECK(clear[0] == 0.25f && clear[1] == 0.5f && clear[2] == 0.75f && clear[3] == 1.0f && clear[4] == -7.0f,
		"glGetFloatv(GL_COLOR_CLEAR_VALUE) gives 4 values (%g %g %g %g, then %g)", clear[0], clear[1], clear[2],
		clear[3], clear[4]);

	GLint viewport[5] = { 0, 0, 0, 0, 12345 };
	glViewport(1, 2, 30, 40);
	glGetIntegerv(GL_VIEWPORT, viewport);
	CHECK(viewport[0] == 1 && viewport[1] == 2 && viewport[2] == 30 && viewport[3] == 40 && viewport[4] == 12345,
		"glGetIntegerv(GL_VIEWPORT) (%d %d %d %d, then %d)", viewport[0], viewport[1], viewport[2], viewport[3],
		viewport[4]);
	glViewport(0, 0, SIZE, SIZE);

	GLint swap = -1;
	glGetIntegerv(GL_UNPACK_SWAP_BYTES, &swap);
	CHECK(swap == 0, "GL_UNPACK_SWAP_BYTES is off (%d)", swap);

	const float m[16] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };
	float back[16] = { 0 };
	glMatrixMode(GL_MODELVIEW);
	glLoadMatrixf(m);
	glGetFloatv(GL_MODELVIEW_MATRIX, back);
	CHECK(memcmp(m, back, sizeof(m)) == 0, "glLoadMatrixf and GL_MODELVIEW_MATRIX (%g ... %g)", back[0], back[15]);
	glLoadIdentity();

	const float ambient[4] = { 0.125f, 0.25f, 0.375f, 0.5f };
	float light[4] = { 0 };
	glLightfv(GL_LIGHT0, GL_AMBIENT, ambient);
	glGetLightfv(GL_LIGHT0, GL_AMBIENT, light);
	CHECK(memcmp(ambient, light, sizeof(light)) == 0, "glLightfv and glGetLightfv (%g %g %g %g)", light[0],
		light[1], light[2], light[3]);

	GLuint names[3] = { 0 };
	glGenTextures(3, names);
	CHECK(names[0] && names[1] && names[2] && names[0] != names[1] && names[1] != names[2],
		"glGenTextures(3) (%u %u %u)", names[0], names[1], names[2]);
	glBindTexture(GL_TEXTURE_2D, names[2]);
	CHECK(glIsTexture(names[2]), "the third texture is one");
	glBindTexture(GL_TEXTURE_2D, 0);
	glDeleteTextures(3, names);
	CHECK(!glIsTexture(names[2]), "glDeleteTextures(3) deleted the third");
}

static void pixels(void)
{
	GLuint tex;
	glGenTextures(1, &tex);
	glBindTexture(GL_TEXTURE_2D, tex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);

	// packed: the most significant byte of each integer is red
	const uint32_t packed[2] = { 0x11223344u, 0x55667788u };
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 2, 1, 0, GL_RGBA, GL_UNSIGNED_INT_8_8_8_8, packed);
	unsigned char bytes[8] = { 0 };
	glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, bytes);
	CHECK(bytes[0] == 0x11 && bytes[3] == 0x44 && bytes[4] == 0x55 && bytes[7] == 0x88,
		"GL_UNSIGNED_INT_8_8_8_8 texels (%02x %02x %02x %02x %02x %02x %02x %02x)", bytes[0], bytes[1], bytes[2],
		bytes[3], bytes[4], bytes[5], bytes[6], bytes[7]);
	uint32_t back[2] = { 0 };
	glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_INT_8_8_8_8, back);
	CHECK(back[0] == packed[0] && back[1] == packed[1], "and read back the same way (%08x %08x)", back[0], back[1]);

	const uint16_t shorts[2] = { 0x1234, 0xfedc };
	glTexImage2D(GL_TEXTURE_2D, 0, GL_R16, 2, 1, 0, GL_RED, GL_UNSIGNED_SHORT, shorts);
	uint16_t shorts_back[2] = { 0 };
	glGetTexImage(GL_TEXTURE_2D, 0, GL_RED, GL_UNSIGNED_SHORT, shorts_back);
	CHECK(shorts_back[0] == 0x1234 && shorts_back[1] == 0xfedc, "GL_UNSIGNED_SHORT texels (%04x %04x)",
		shorts_back[0], shorts_back[1]);

	const float floats[2] = { 0.5f, -2.25f };
	glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, 2, 1, 0, GL_RED, GL_FLOAT, floats);
	float floats_back[2] = { 0 };
	glGetTexImage(GL_TEXTURE_2D, 0, GL_RED, GL_FLOAT, floats_back);
	CHECK(floats_back[0] == 0.5f && floats_back[1] == -2.25f, "GL_FLOAT texels (%g %g)", floats_back[0],
		floats_back[1]);

	glBindTexture(GL_TEXTURE_2D, 0);
	glDeleteTextures(1, &tex);
}

static void arrays(void)
{
	glClearColor(0, 0, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();

	// the left half, green, from float vertices and byte colours
	static const float left[8] = { -1, -1, 0, -1, 0, 1, -1, 1 };
	static const unsigned char green[16] = { 0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255 };
	glEnableClientState(GL_VERTEX_ARRAY);
	glEnableClientState(GL_COLOR_ARRAY);
	glVertexPointer(2, GL_FLOAT, 0, left);
	glColorPointer(4, GL_UNSIGNED_BYTE, 0, green);
	glDrawArrays(GL_QUADS, 0, 4);
	CHECK(read_rgba(16, 32) == 0x00ff00ff, "glDrawArrays with float vertices (0x%08x)", read_rgba(16, 32));
	void* pointer = NULL;
	glGetPointerv(GL_VERTEX_ARRAY_POINTER, &pointer);
	CHECK(pointer == (void*)left, "glGetPointerv gives the program's array back");
	glDisableClientState(GL_COLOR_ARRAY);

	// the right half, red, from short vertices (window coordinates) and short indices
	glMatrixMode(GL_PROJECTION);
	glOrtho(0, SIZE, 0, SIZE, -1, 1);
	static const short right[10] = { 999, 999, SIZE / 2, 0, SIZE, 0, SIZE, SIZE, SIZE / 2, SIZE };
	static const unsigned short indices[4] = { 1, 2, 3, 4 };
	glColor4f(1, 0, 0, 1);
	glVertexPointer(2, GL_SHORT, 0, right);
	glDrawElements(GL_QUADS, 4, GL_UNSIGNED_SHORT, indices);
	CHECK(read_rgba(48, 32) == 0xff0000ff && read_rgba(16, 32) == 0x00ff00ff,
		"glDrawElements with short vertices and indices (0x%08x)", read_rgba(48, 32));
	glDisableClientState(GL_VERTEX_ARRAY);
	glLoadIdentity();
	glMatrixMode(GL_MODELVIEW);

	uint32_t packed = 0;
	glReadPixels(48, 32, 1, 1, GL_RGBA, GL_UNSIGNED_INT_8_8_8_8, &packed);
	CHECK(packed == 0xff0000ffu, "glReadPixels as GL_UNSIGNED_INT_8_8_8_8 (0x%08x)", packed);

	// glArrayElement: float vertices and float colours between glBegin and glEnd, byte colours as they are, and a
	// colour set by an element outside them
	static const float quads[16] = { -1, -1, 0, -1, 0, 1, -1, 1, 0, -1, 1, -1, 1, 1, 0, 1 };
	static const float blue[32] = { 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1,
		1, 1, 0, 1 };
	glClear(GL_COLOR_BUFFER_BIT);
	glEnableClientState(GL_VERTEX_ARRAY);
	glEnableClientState(GL_COLOR_ARRAY);
	glVertexPointer(2, GL_FLOAT, 0, quads);
	glColorPointer(4, GL_FLOAT, 0, blue);
	glBegin(GL_QUADS);
	for (int i = 0; i < 8; i++)
		glArrayElement(i);
	glEnd();
	CHECK(read_rgba(16, 32) == 0x0000ffff && read_rgba(48, 32) == 0xffff00ff,
		"glArrayElement with float vertices and colours (0x%08x 0x%08x)", read_rgba(16, 32), read_rgba(48, 32));
	glColorPointer(4, GL_UNSIGNED_BYTE, 0, green);
	glBegin(GL_QUADS);
	for (int i = 0; i < 4; i++)
		glArrayElement(i);
	glEnd();
	CHECK(read_rgba(16, 32) == 0x00ff00ff, "glArrayElement with byte colours (0x%08x)", read_rgba(16, 32));
	glDisableClientState(GL_VERTEX_ARRAY);
	glColorPointer(4, GL_FLOAT, 0, blue);
	glArrayElement(4);
	float current[4] = { 0 };
	glGetFloatv(GL_CURRENT_COLOR, current);
	CHECK(current[0] == 1 && current[1] == 1 && current[2] == 0,
		"glArrayElement outside glBegin sets the colour (%g %g %g)", current[0], current[1], current[2]);
	glDisableClientState(GL_COLOR_ARRAY);

	// a texture of a red and a green texel, sampled at the green one by float texture coordinates
	GLuint tex;
	static const unsigned char texels[8] = { 255, 0, 0, 255, 0, 255, 0, 255 };
	glGenTextures(1, &tex);
	glBindTexture(GL_TEXTURE_2D, tex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 2, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, texels);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
	glEnable(GL_TEXTURE_2D);
	static const float whole[8] = { -1, -1, 1, -1, 1, 1, -1, 1 };
	static const float at_green[8] = { 0.75f, 0.5f, 0.75f, 0.5f, 0.75f, 0.5f, 0.75f, 0.5f };
	glEnableClientState(GL_VERTEX_ARRAY);
	glEnableClientState(GL_TEXTURE_COORD_ARRAY);
	glVertexPointer(2, GL_FLOAT, 0, whole);
	glTexCoordPointer(2, GL_FLOAT, 0, at_green);
	glDrawArrays(GL_QUADS, 0, 4);
	CHECK(read_rgba(8, 8) == 0x00ff00ff && read_rgba(56, 56) == 0x00ff00ff,
		"glDrawArrays with float texture coordinates (0x%08x)", read_rgba(8, 8));
	glDisableClientState(GL_TEXTURE_COORD_ARRAY);
	glDisableClientState(GL_VERTEX_ARRAY);
	glDisable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, 0);
	glDeleteTextures(1, &tex);
}

static void shaders(void)
{
	static const char* source[2] = { "uniform vec4 colour;\n", "void main() { gl_FragColor = colour; }\n" };
	const GLint lengths[2] = { (GLint)strlen(source[0]), -1 };
	GLuint shader = pglCreateShader(GL_FRAGMENT_SHADER);
	pglShaderSource(shader, 2, source, lengths);
	pglCompileShader(shader);
	GLint ok = 0;
	pglGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
	CHECK(ok == 1, "a fragment shader from two strings compiles (%d)", ok);
	GLuint program = pglCreateProgram();
	pglAttachShader(program, shader);
	pglLinkProgram(program);
	ok = 0;
	pglGetProgramiv(program, GL_LINK_STATUS, &ok);
	CHECK(ok == 1, "and links (%d)", ok);
	pglUseProgram(program);
	const GLint location = pglGetUniformLocation(program, "colour");
	const float blue[4] = { 0, 0, 1, 1 };
	pglUniform4fv(location, 1, blue);
	float back[4] = { 0 };
	pglGetUniformfv(program, location, back);
	CHECK(memcmp(back, blue, sizeof(back)) == 0, "glUniform4fv and glGetUniformfv (%g %g %g %g)", back[0], back[1],
		back[2], back[3]);
	glRectf(-1, -1, 1, 1);
	CHECK(read_rgba(32, 32) == 0x0000ffff, "the shader draws blue (0x%08x)", read_rgba(32, 32));
	pglUseProgram(0);

	// a vertex shader whose positions come from a generic attribute array: the top half, in another colour
	static const char* vertex_source = "attribute vec2 position;\nvoid main() { gl_Position = vec4(position, 0.0, 1.0); }\n";
	GLuint vertex = pglCreateShader(GL_VERTEX_SHADER);
	pglShaderSource(vertex, 1, &vertex_source, NULL);
	pglCompileShader(vertex);
	GLuint attributes = pglCreateProgram();
	pglAttachShader(attributes, vertex);
	pglAttachShader(attributes, shader);
	pglBindAttribLocation(attributes, 3, "position");
	pglLinkProgram(attributes);
	ok = 0;
	pglGetProgramiv(attributes, GL_LINK_STATUS, &ok);
	CHECK(ok == 1, "a program with a generic attribute links (%d)", ok);
	pglUseProgram(attributes);
	const float yellow[4] = { 1, 1, 0, 1 };
	pglUniform4fv(pglGetUniformLocation(attributes, "colour"), 1, yellow);
	static const float top[8] = { -1, 0, 1, 0, 1, 1, -1, 1 };
	pglEnableVertexAttribArray(3);
	pglVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, 0, top);
	glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
	pglDisableVertexAttribArray(3);
	pglUseProgram(0);
	CHECK(read_rgba(32, 48) == 0xffff00ff && read_rgba(32, 16) == 0x0000ffff,
		"glVertexAttribPointer with float positions (0x%08x above, 0x%08x below)", read_rgba(32, 48),
		read_rgba(32, 16));
}

// Vertices and indices in buffer objects: uploaded as the program has them (glBufferData and glBufferSubData), typed
// only by the draw that reads them
static void vertex_buffers(void)
{
	glClearColor(0, 0, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();

	// the lower left quarter, blue, from float vertices (the first is not used) and short indices in buffers
	static const float quad[10] = { 9, 9, -1, -1, 0, -1, 0, 0, -1, 0 };
	static const unsigned short indices[4] = { 1, 2, 3, 4 };
	GLuint buffers[3] = { 0 };
	pglGenBuffers(3, buffers);
	pglBindBuffer(GL_ARRAY_BUFFER, buffers[0]);
	pglBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
	pglBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffers[1]);
	pglBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);
	glEnableClientState(GL_VERTEX_ARRAY);
	glVertexPointer(2, GL_FLOAT, 0, (void*)0);
	glColor4f(0, 0, 1, 1);
	glDrawElements(GL_QUADS, 4, GL_UNSIGNED_SHORT, (void*)0);
	CHECK(read_rgba(16, 16) == 0x0000ffff && read_rgba(48, 48) == 0x000000ff,
		"glDrawElements with float vertices and short indices in buffers (0x%08x)", read_rgba(16, 16));

	// the upper right quarter, yellow, from vertices uploaded with glBufferSubData (at an offset) and glDrawArrays
	static const float upper[8] = { 0, 0, 1, 0, 1, 1, 0, 1 };
	pglBindBuffer(GL_ARRAY_BUFFER, buffers[2]);
	pglBufferData(GL_ARRAY_BUFFER, 8 + sizeof(upper), NULL, GL_STATIC_DRAW);
	pglBufferSubData(GL_ARRAY_BUFFER, 8, sizeof(upper), upper);
	glVertexPointer(2, GL_FLOAT, 0, (void*)0);
	glColor4f(1, 1, 0, 1);
	glDrawArrays(GL_QUADS, 1, 4);
	CHECK(read_rgba(48, 48) == 0xffff00ff && read_rgba(16, 16) == 0x0000ffff,
		"glDrawArrays with float vertices uploaded with glBufferSubData (0x%08x)", read_rgba(48, 48));
	void* pointer = &pointer;
	glGetPointerv(GL_VERTEX_ARRAY_POINTER, &pointer);
	CHECK(pointer == NULL, "the array still points at the start of its buffer after the draws");

	glDisableClientState(GL_VERTEX_ARRAY);
	pglBindBuffer(GL_ARRAY_BUFFER, 0);
	pglBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
	pglDeleteBuffers(3, buffers);
}

static void pack_buffer(void)
{
	GLuint buffer = 0;
	pglGenBuffers(1, &buffer);
	pglBindBuffer(GL_PIXEL_PACK_BUFFER, buffer);
	pglBufferData(GL_PIXEL_PACK_BUFFER, 4, NULL, GL_STREAM_READ);
	glReadPixels(32, 16, 1, 1, GL_RGBA, GL_UNSIGNED_INT_8_8_8_8, (void*)0);
	const uint32_t* mapped = pglMapBuffer(GL_PIXEL_PACK_BUFFER, GL_READ_ONLY);
	CHECK(mapped != NULL && *mapped == 0x0000ffffu, "glReadPixels into a pack buffer, mapped (0x%08x)",
		mapped ? *mapped : 0);
	if (mapped)
		pglUnmapBuffer(GL_PIXEL_PACK_BUFFER);
	pglBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
	pglDeleteBuffers(1, &buffer);
}

static void lists_and_feedback(void)
{
	const GLuint base = glGenLists(2);
	glNewList(base + 1, GL_COMPILE);
	glColor4f(0, 0, 1, 1);
	glEndList();
	glColor4f(1, 1, 1, 1);
	const unsigned short which[1] = { 1 };
	glListBase(base);
	glCallLists(1, GL_UNSIGNED_SHORT, which);
	float colour[4] = { 0 };
	glGetFloatv(GL_CURRENT_COLOR, colour);
	CHECK(colour[0] == 0 && colour[2] == 1, "glCallLists with GL_UNSIGNED_SHORT names (%g %g %g %g)", colour[0],
		colour[1], colour[2], colour[3]);
	glDeleteLists(base, 2);

	float feedback[16] = { 0 };
	glFeedbackBuffer(16, GL_2D, feedback);
	glRenderMode(GL_FEEDBACK);
	glBegin(GL_POINTS);
	glVertex2f(0.5f, 0.5f);
	glEnd();
	const GLint values = glRenderMode(GL_RENDER);
	CHECK(values == 3 && feedback[0] == (float)GL_POINT_TOKEN && fabsf(feedback[1] - 48) < 0.01f &&
		fabsf(feedback[2] - 48) < 0.01f, "the feedback buffer (%d values: %g %g %g)", values, feedback[0],
		feedback[1], feedback[2]);

	GLuint selection[16] = { 0 };
	glSelectBuffer(16, selection);
	glRenderMode(GL_SELECT);
	glInitNames();
	glPushName(7);
	glBegin(GL_POINTS);
	glVertex2f(0.5f, 0.5f);
	glEnd();
	const GLint hits = glRenderMode(GL_RENDER);
	CHECK(hits == 1 && selection[0] == 1 && selection[3] == 7, "the selection buffer (%d hits: %u names, name %u)",
		hits, selection[0], selection[3]);
}

// The colour of the left and of the right half after one glBegin block of elements 0..3
static void element_quad(uint32_t* left, uint32_t* right)
{
	glClear(GL_COLOR_BUFFER_BIT);
	glBegin(GL_QUADS);
	for (int i = 0; i < 4; i++)
		glArrayElement(i);
	glEnd();
	*left = read_rgba(16, 32);
	*right = read_rgba(48, 32);
}

#define CHECK_QUAD(l, r, what) do { uint32_t a_, b_; element_quad(&a_, &b_); \
		CHECK(a_ == (l) && b_ == (r), "glArrayElement after %s (0x%08x 0x%08x)", what, a_, b_); } while (0)

// Changes of client array state between two glBegin blocks are seen by glArrayElement, through each call that makes one
static void array_state(EGLDisplay display, EGLSurface surface, EGLConfig config, EGLContext context)
{
	const uint32_t red = 0xff0000ffu, green = 0x00ff00ffu, black = 0x000000ffu, blue = 0x0000ffffu;
	static const float left[8] = { -1, -1, 0, -1, 0, 1, -1, 1 };
	static const float right[8] = { 0, -1, 1, -1, 1, 1, 0, 1 };
	static const unsigned char reds[16] = { 255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255 };
	static const unsigned char greens[16] = { 0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255 };

	glClearColor(0, 0, 0, 1);
	glDisable(GL_TEXTURE_2D);
	glColor4f(0, 0, 1, 1);
	glEnableClientState(GL_VERTEX_ARRAY);
	glEnableClientState(GL_COLOR_ARRAY);
	glVertexPointer(2, GL_FLOAT, 0, left);
	glColorPointer(4, GL_UNSIGNED_BYTE, 0, reds);
	CHECK_QUAD(red, black, "setting the arrays");
	glColorPointer(4, GL_UNSIGNED_BYTE, 0, greens);
	CHECK_QUAD(green, black, "glColorPointer");
	glVertexPointer(2, GL_FLOAT, 0, right);
	CHECK_QUAD(black, green, "glVertexPointer");
	glDisableClientState(GL_COLOR_ARRAY);
	glColor4f(0, 0, 1, 1);
	CHECK_QUAD(black, blue, "glDisableClientState");
	glEnableClientState(GL_COLOR_ARRAY);
	CHECK_QUAD(black, green, "glEnableClientState");

	glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
	glVertexPointer(2, GL_FLOAT, 0, left);
	glColorPointer(4, GL_UNSIGNED_BYTE, 0, reds);
	CHECK_QUAD(red, black, "a change under glPushClientAttrib");
	glPopClientAttrib();
	CHECK_QUAD(black, green, "glPopClientAttrib");

	// C4UB_V2F: a colour and a position per element, over the right half
	struct { unsigned char c[4]; float v[2]; } interleaved[4];
	for (int i = 0; i < 4; i++) {
		memcpy(interleaved[i].c, reds, 4);
		memcpy(interleaved[i].v, right + 2 * i, sizeof(interleaved[i].v));
	}
	glInterleavedArrays(GL_C4UB_V2F, 0, interleaved);
	CHECK_QUAD(black, red, "glInterleavedArrays");

	// generic attribute 0 takes the place of the vertex array
	pglEnableVertexAttribArray(0);
	pglVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, left);
	CHECK_QUAD(red, black, "glVertexAttribPointer");
	pglDisableVertexAttribArray(0);
	CHECK_QUAD(black, red, "glDisableVertexAttribArray");

	// a vertex array object has arrays of its own, none enabled in a new one
	PFNGLGENVERTEXARRAYSPROC gen = (PFNGLGENVERTEXARRAYSPROC)eglGetProcAddress("glGenVertexArrays");
	PFNGLBINDVERTEXARRAYPROC bind = (PFNGLBINDVERTEXARRAYPROC)eglGetProcAddress("glBindVertexArray");
	if (gen != NULL && bind != NULL) {
		GLuint object = 0;
		gen(1, &object);
		bind(object);
		CHECK_QUAD(black, black, "glBindVertexArray of a new object");
		bind(0);
		CHECK_QUAD(black, red, "glBindVertexArray back");
	}

	// each context has its own
	EGLContext other = eglCreateContext(display, config, EGL_NO_CONTEXT, NULL);
	CHECK(other != EGL_NO_CONTEXT && eglMakeCurrent(display, surface, surface, other), "a second context");
	glViewport(0, 0, SIZE, SIZE);
	glClearColor(0, 0, 0, 1);
	glEnableClientState(GL_VERTEX_ARRAY);
	glEnableClientState(GL_COLOR_ARRAY);
	glVertexPointer(2, GL_FLOAT, 0, left);
	glColorPointer(4, GL_UNSIGNED_BYTE, 0, greens);
	CHECK_QUAD(green, black, "setting the arrays of a second context");
	eglMakeCurrent(display, surface, surface, context);
	CHECK_QUAD(black, red, "a switch back to the first context");
	eglMakeCurrent(display, surface, surface, other);
	CHECK_QUAD(green, black, "a switch to the second context again");
	eglMakeCurrent(display, surface, surface, context);
	eglDestroyContext(display, other);

	glDisableClientState(GL_COLOR_ARRAY);
	glDisableClientState(GL_VERTEX_ARRAY);
}

int main(void)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	EGLDisplay display = eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL);
	EGLint major = 0, minor = 0;
	const EGLBoolean initialized = display != EGL_NO_DISPLAY && eglInitialize(display, &major, &minor);
	CHECK(initialized, "EGL %d.%d on the surfaceless platform", major, minor);
	if (!initialized || !eglBindAPI(EGL_OPENGL_API))
		return 1;
	const EGLint config_attributes[] = { EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
		EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE };
	EGLConfig config;
	EGLint configs = 0;
	CHECK(eglChooseConfig(display, config_attributes, &config, 1, &configs) && configs == 1, "an RGBA8 config");
	const EGLint surface_attributes[] = { EGL_WIDTH, SIZE, EGL_HEIGHT, SIZE, EGL_NONE };
	EGLSurface surface = eglCreatePbufferSurface(display, config, surface_attributes);
	EGLContext context = eglCreateContext(display, config, EGL_NO_CONTEXT, NULL);
	CHECK(surface != EGL_NO_SURFACE && context != EGL_NO_CONTEXT, "a %dx%d pbuffer and a context", SIZE, SIZE);
	if (surface == EGL_NO_SURFACE || context == EGL_NO_CONTEXT || !eglMakeCurrent(display, surface, surface, context))
		return 1;
	const char* version = (const char*)glGetString(GL_VERSION);
	CHECK(version != NULL, "GL_VERSION %s", version ? version : "(none)");
	CHECK(load_functions(), "eglGetProcAddress gives the functions after OpenGL 1.1");

	queries();
	pixels();
	arrays();
	shaders();
	pack_buffer();
	vertex_buffers();
	lists_and_feedback();
	array_state(display, surface, config, context);
	CHECK(glGetError() == GL_NO_ERROR, "no GL error");

	eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
	eglDestroyContext(display, context);
	eglDestroySurface(display, surface);
	eglTerminate(display);
	printf("%s (%d failures)\n", failures ? "FAIL" : "PASS", failures);
	return failures ? 1 : 0;
}
