// Copyright (C) 2026 Lubos Dolezel
//
// OpenGL entry points whose arguments are arrays of pointers, or a pointer to a pointer the library fills in:
// glShaderSource (several strings with and without lengths), glGetUniformIndices and glTransformFeedbackVaryings
// (arrays of names), glMultiDrawElements (an array of index pointers), glGetPointerv and glGetVertexAttribPointerv
// (pointers given earlier come back). Behaviour per the OpenGL 2.1 and 3.x specifications. A 32-bit program reaches
// the host library through the i386 bridge, where these need their arrays widened; the test runs in both
// architectures. Needs an offscreen OpenGL context (a host EGL driver).
#define GL_GLEXT_PROTOTYPES 1
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)
#define CHECK_EQ(a, b) do { long _a = (long) (a), _b = (long) (b); if (_a != _b) { printf("FAIL %d: %s = %ld, expected %ld\n", __LINE__, #a, _a, _b); g_failures++; } } while (0)

enum { W = 8, H = 4 };

static void shaderSource(void)
{
	// Three pieces, the middle one with an explicit length that cuts off its tail, the others NUL-terminated (a
	// negative length).
	const char *pieces[3] = {
		"void main() {\n",
		"  gl_FragColor = vec4(0.0, 1.0, 0.0, 1.0);\nTHIS IS CUT OFF",
		"}\n",
	};
	const GLint lengths[3] = { -1, (GLint) strlen("  gl_FragColor = vec4(0.0, 1.0, 0.0, 1.0);\n"), -1 };
	const char *expected = "void main() {\n  gl_FragColor = vec4(0.0, 1.0, 0.0, 1.0);\n}\n";

	GLuint shader = glCreateShader(GL_FRAGMENT_SHADER);
	CHECK(shader != 0);
	glShaderSource(shader, 3, pieces, lengths);
	GLint len = 0;
	glGetShaderiv(shader, GL_SHADER_SOURCE_LENGTH, &len);
	CHECK_EQ(len, strlen(expected) + 1);
	char back[256] = { 0 };
	GLsizei got = 0;
	glGetShaderSource(shader, sizeof(back), &got, back);
	CHECK_EQ(got, strlen(expected));
	CHECK(strcmp(back, expected) == 0);
	glCompileShader(shader);
	GLint ok = 0;
	glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
	CHECK_EQ(ok, GL_TRUE);

	// All pieces NUL-terminated (lengths NULL).
	const char *two[2] = { "void main() ", "{ gl_FragColor = vec4(1.0); }\n" };
	glShaderSource(shader, 2, two, NULL);
	memset(back, 0, sizeof(back));
	glGetShaderSource(shader, sizeof(back), &got, back);
	CHECK(strcmp(back, "void main() { gl_FragColor = vec4(1.0); }\n") == 0);
	glCompileShader(shader);
	glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
	CHECK_EQ(ok, GL_TRUE);

	// A negative count is GL_INVALID_VALUE.
	while (glGetError() != GL_NO_ERROR)
		;
	glShaderSource(shader, -1, two, NULL);
	CHECK_EQ(glGetError(), GL_INVALID_VALUE);
	glDeleteShader(shader);
}

static GLuint buildProgram(const char *vs, const char *fs)
{
	GLuint v = glCreateShader(GL_VERTEX_SHADER), f = glCreateShader(GL_FRAGMENT_SHADER);
	glShaderSource(v, 1, &vs, NULL);
	glShaderSource(f, 1, &fs, NULL);
	glCompileShader(v);
	glCompileShader(f);
	GLuint p = glCreateProgram();
	glAttachShader(p, v);
	glAttachShader(p, f);
	glDeleteShader(v);
	glDeleteShader(f);
	return p;
}

static int glVersionAtLeast(int major, int minor)
{
	const char *version = (const char *) glGetString(GL_VERSION);
	int ma = 0, mi = 0;
	if (version == NULL || sscanf(version, "%d.%d", &ma, &mi) != 2)
		return 0;
	return ma > major || (ma == major && mi >= minor);
}

static void namedArrays(void)
{
	if (!glVersionAtLeast(3, 2)) {
		printf("SKIP glGetUniformIndices and glTransformFeedbackVaryings: GL %s\n", glGetString(GL_VERSION));
		return;
	}
	GLuint p = buildProgram(
		"#version 150\n"
		"uniform Block { vec4 first; vec4 second; };\n"
		"in vec4 position;\n"
		"out vec4 varA;\n"
		"out float varB;\n"
		"void main() { varA = first; varB = second.x; gl_Position = position; }\n",
		"#version 150\n"
		"in vec4 varA;\n"
		"in float varB;\n"
		"out vec4 color;\n"
		"void main() { color = varA * varB; }\n");

	const char *varyings[2] = { "varB", "varA" };
	glTransformFeedbackVaryings(p, 2, varyings, GL_SEPARATE_ATTRIBS);
	glLinkProgram(p);
	GLint ok = 0;
	glGetProgramiv(p, GL_LINK_STATUS, &ok);
	CHECK_EQ(ok, GL_TRUE);
	GLint count = 0;
	glGetProgramiv(p, GL_TRANSFORM_FEEDBACK_VARYINGS, &count);
	CHECK_EQ(count, 2);
	char name[32];
	GLsizei len = 0, size = 0;
	GLenum type = 0;
	glGetTransformFeedbackVarying(p, 0, sizeof(name), &len, &size, &type, name);
	CHECK(strcmp(name, "varB") == 0);
	CHECK_EQ(type, GL_FLOAT);
	glGetTransformFeedbackVarying(p, 1, sizeof(name), &len, &size, &type, name);
	CHECK(strcmp(name, "varA") == 0);
	CHECK_EQ(type, GL_FLOAT_VEC4);

	// Names that do not exist give GL_INVALID_INDEX in their place.
	const char *names[3] = { "second", "nonexistent", "first" };
	GLuint indices[3] = { 7, 7, 7 };
	glGetUniformIndices(p, 3, names, indices);
	CHECK(indices[0] != GL_INVALID_INDEX);
	CHECK_EQ(indices[1], GL_INVALID_INDEX);
	CHECK(indices[2] != GL_INVALID_INDEX);
	CHECK(indices[0] != indices[2]);
	GLchar back[32];
	if (indices[2] != GL_INVALID_INDEX) {
		glGetActiveUniformName(p, indices[2], sizeof(back), &len, back);
		CHECK(strcmp(back, "first") == 0);
	}
	glDeleteProgram(p);
}

static void pointerQueries(void)
{
	static const GLfloat vertices[8] = { 0 };
	static const GLfloat colors[16] = { 0 };
	GLvoid *back = (GLvoid *) 1;

	glVertexPointer(2, GL_FLOAT, 0, vertices);
	glGetPointerv(GL_VERTEX_ARRAY_POINTER, &back);
	CHECK(back == (GLvoid *) vertices);
	glColorPointer(4, GL_FLOAT, 0, colors);
	glGetPointerv(GL_COLOR_ARRAY_POINTER, &back);
	CHECK(back == (GLvoid *) colors);

	glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, 0, colors + 4);
	back = (GLvoid *) 1;
	glGetVertexAttribPointerv(3, GL_VERTEX_ATTRIB_ARRAY_POINTER, &back);
	CHECK(back == (GLvoid *) (colors + 4));
	glVertexPointer(2, GL_FLOAT, 0, NULL);
	glGetPointerv(GL_VERTEX_ARRAY_POINTER, &back);
	CHECK(back == NULL);
}

// Two separate quads of one vertex array, each with its own index array in client memory, drawn by one
// glMultiDrawElements: the left and right quarters of the framebuffer are covered, the middle is not.
static void multiDrawElements(void)
{
	GLuint fb = 0, rb = 0;
	glGenFramebuffersEXT(1, &fb);
	glGenRenderbuffersEXT(1, &rb);
	glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, rb);
	glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT, GL_RGBA8, W, H);
	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, fb);
	glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_RENDERBUFFER_EXT, rb);
	CHECK_EQ(glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT), GL_FRAMEBUFFER_COMPLETE_EXT);

	glViewport(0, 0, W, H);
	glUseProgram(0);
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	glClearColor(0, 0, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	glColor4f(1, 0, 0, 1);

	static const GLfloat vertices[] = {
		-1, -1, -0.5f, -1, -0.5f, 1, -1, 1, // left quarter
		0.5f, -1, 1, -1, 1, 1, 0.5f, 1, // right quarter
	};
	static const GLushort left[6] = { 0, 1, 2, 0, 2, 3 };
	static const GLushort right[6] = { 4, 5, 6, 4, 6, 7 };
	const GLvoid *indices[2] = { left, right };
	const GLsizei counts[2] = { 6, 6 };
	glEnableClientState(GL_VERTEX_ARRAY);
	glVertexPointer(2, GL_FLOAT, 0, vertices);
	glMultiDrawElements(GL_TRIANGLES, counts, GL_UNSIGNED_SHORT, indices, 2);
	glDisableClientState(GL_VERTEX_ARRAY);
	CHECK_EQ(glGetError(), GL_NO_ERROR);

	unsigned char pixels[W * H * 4];
	memset(pixels, 0x55, sizeof(pixels));
	glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
	const unsigned char *row = pixels + (H / 2) * W * 4;
	CHECK_EQ(row[0 * 4 + 0], 255);          // left quarter: red
	CHECK_EQ(row[(W / 2) * 4 + 0], 0);      // middle: clear colour
	CHECK_EQ(row[(W - 1) * 4 + 0], 255);    // right quarter: red

	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, 0);
	glDeleteRenderbuffersEXT(1, &rb);
	glDeleteFramebuffersEXT(1, &fb);
}

int main(void)
{
	CGLPixelFormatAttribute attrs[] = { kCGLPFAColorSize, 24, kCGLPFAAlphaSize, 8, 0 };
	CGLPixelFormatObj format = NULL;
	GLint screens = 0;
	CGLContextObj ctx = NULL;
	if (CGLChoosePixelFormat(attrs, &format, &screens) != kCGLNoError || format == NULL ||
	    CGLCreateContext(format, NULL, &ctx) != kCGLNoError || ctx == NULL) {
		printf("FAIL: no OpenGL context\n");
		return 1;
	}
	CGLReleasePixelFormat(format);
	CHECK_EQ(CGLSetCurrentContext(ctx), kCGLNoError);

	shaderSource();
	pointerQueries();
	multiDrawElements();
	CGLSetCurrentContext(NULL);
	CGLReleaseContext(ctx);

	// The names arrays of GL 3 programs, in a 3.2 core profile context.
	CGLPixelFormatAttribute core[] = { kCGLPFAOpenGLProfile, (CGLPixelFormatAttribute) kCGLOGLPVersion_3_2_Core, 0 };
	format = NULL;
	ctx = NULL;
	if (CGLChoosePixelFormat(core, &format, &screens) != kCGLNoError || format == NULL ||
	    CGLCreateContext(format, NULL, &ctx) != kCGLNoError || ctx == NULL) {
		printf("FAIL: no 3.2 core profile context\n");
		return 1;
	}
	CGLReleasePixelFormat(format);
	CHECK_EQ(CGLSetCurrentContext(ctx), kCGLNoError);
	namedArrays();
	CGLSetCurrentContext(NULL);
	CGLReleaseContext(ctx);
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures != 0;
}
