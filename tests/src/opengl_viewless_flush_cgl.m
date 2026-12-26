// Copyright (C) 2026 Lubos Dolezel
//
// The case of opengl_viewless_flush for a program that uses CGL alone and so registers no window system: its context
// without a drawable can be cleared, flushed, finished and released.
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    CGLPixelFormatAttribute attributes[] = { kCGLPFADoubleBuffer, (CGLPixelFormatAttribute) 0 };
    CGLPixelFormatObj format = NULL;
    GLint screens = 0;
    CGLContextObj context = NULL;
    if (CGLChoosePixelFormat(attributes, &format, &screens) != kCGLNoError || format == NULL
            || CGLCreateContext(format, NULL, &context) != kCGLNoError) {
        printf("SKIP: no OpenGL context\n");
        return 77;
    }
    CHECK(CGLSetCurrentContext(context) == kCGLNoError);

    glClearColor(1, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glFlush();
    CHECK(glGetError() == GL_NO_ERROR);
    glClear(GL_COLOR_BUFFER_BIT);
    glFinish();
    CHECK(glGetError() == GL_NO_ERROR);
    glClear(GL_COLOR_BUFFER_BIT);
    CHECK(CGLSetCurrentContext(NULL) == kCGLNoError);

    CGLReleaseContext(context);
    CGLReleasePixelFormat(format);
    printf(failures ? "FAILED\n" : "PASS\n");
    return failures ? 1 : 0;
}
