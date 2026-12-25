// glHint(GL_TRANSFORM_HINT_APPLE) (GL_APPLE_transform_hint, which the framework
// advertises) is accepted although the host's OpenGL does not know the target;
// a mode that is no hint mode still gives GL_INVALID_ENUM. Needs an offscreen
// OpenGL context (a host EGL driver).
// CFLAGS: -framework OpenGL
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;

#define CHECK_EQ(a, b) do { long _a = (long) (a), _b = (long) (b); if (_a != _b) { printf("FAIL %d: %s = 0x%lx, expected 0x%lx\n", __LINE__, #a, _a, _b); g_failures++; } } while (0)

int main(void)
{
	CGLPixelFormatAttribute attrs[] = { 0 };
	CGLPixelFormatObj format = NULL;
	GLint screens = 0;
	CGLContextObj context = NULL;
	if (CGLChoosePixelFormat(attrs, &format, &screens) != kCGLNoError ||
	    CGLCreateContext(format, NULL, &context) != kCGLNoError || context == NULL) {
		printf("FAIL: no offscreen context\n");
		return 1;
	}
	CGLDestroyPixelFormat(format);
	if (CGLSetCurrentContext(context) != kCGLNoError) {
		printf("FAIL: context not made current\n");
		return 1;
	}
	CHECK_EQ(glGetError(), GL_NO_ERROR);

	const GLenum modes[] = { GL_FASTEST, GL_NICEST, GL_DONT_CARE };
	for (int i = 0; i < 3; i++) {
		glHint(GL_TRANSFORM_HINT_APPLE, modes[i]);
		CHECK_EQ(glGetError(), GL_NO_ERROR);
	}
	glHint(GL_TRANSFORM_HINT_APPLE, GL_LINEAR);
	CHECK_EQ(glGetError(), GL_INVALID_ENUM);

	CGLSetCurrentContext(NULL);
	CGLDestroyContext(context);
	printf(g_failures ? "FAILED\n" : "PASS\n");
	return g_failures ? 1 : 0;
}
