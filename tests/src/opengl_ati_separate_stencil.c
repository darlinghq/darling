// Copyright (C) 2027 Lubos Dolezel
#define GL_GLEXT_PROTOTYPES 1
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdio.h>
#include <string.h>

static int failures;

static void check(const char *label, unsigned got, unsigned expected) {
    if (got != expected) {
        printf("FAIL %s: got %#x, expected %#x\n", label, got, expected);
        failures++;
    }
}

static void state(void) {
    GLint value = -1;
    glGetIntegerv(GL_STENCIL_FUNC, &value);
    check("front function", value, GL_ALWAYS);
    glGetIntegerv(GL_STENCIL_BACK_FUNC_ATI, &value);
    check("back function", value, GL_NOTEQUAL);
    glGetIntegerv(GL_STENCIL_REF, &value);
    check("front reference", value, 7);
    glGetIntegerv(GL_STENCIL_BACK_REF, &value);
    check("back reference", value, 7);
    glGetIntegerv(GL_STENCIL_BACK_PASS_DEPTH_PASS_ATI, &value);
    check("back pass operation", value, GL_REPLACE);
    check("getter error", glGetError(), GL_NO_ERROR);
}

int main(void) {
    const CGLPixelFormatAttribute attributes[] = { kCGLPFAColorSize, 24, 0 };
    CGLPixelFormatObj format;
    CGLContextObj context;
    GLint count;
    if (CGLChoosePixelFormat(attributes, &format, &count) || CGLCreateContext(format, NULL, &context)
        || CGLSetCurrentContext(context)) {
        puts("FAIL could not create legacy context");
        return 1;
    }

    const char *extensions = (const char *) glGetString(GL_EXTENSIONS);
    check("ATI separate stencil advertised", extensions && strstr(extensions, "GL_ATI_separate_stencil") != NULL, 1);

    GLuint framebuffer, storage;
    glGenFramebuffersEXT(1, &framebuffer);
    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, framebuffer);
    glGenRenderbuffersEXT(1, &storage);
    glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, storage);
    glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT, GL_STENCIL_INDEX8_EXT, 8, 8);
    glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT, GL_STENCIL_ATTACHMENT_EXT, GL_RENDERBUFFER_EXT, storage);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    check("framebuffer", glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT), GL_FRAMEBUFFER_COMPLETE_EXT);

    glStencilFuncSeparateATI(GL_ALWAYS, GL_NOTEQUAL, 7, 0xff);
    glStencilOpSeparateATI(GL_FRONT_AND_BACK, GL_KEEP, GL_KEEP, GL_REPLACE);
    state();
    glStencilFuncSeparateATI(0, GL_NEVER, 19, 0);
    check("bad front function", glGetError(), GL_INVALID_ENUM);
    state();
    glStencilFuncSeparateATI(GL_NEVER, 0, 19, 0);
    check("bad back function", glGetError(), GL_INVALID_ENUM);
    state();
    glStencilOpSeparateATI(GL_LEFT, GL_ZERO, GL_ZERO, GL_ZERO);
    check("bad face", glGetError(), GL_INVALID_ENUM);
    state();
    glStencilOpSeparateATI(GL_BACK, GL_ZERO, GL_ZERO, GL_ALWAYS);
    check("bad operation", glGetError(), GL_INVALID_ENUM);
    state();

    glStencilOpSeparateATI(GL_BACK, GL_KEEP, GL_KEEP, GL_INCR_WRAP);
    glViewport(0, 0, 8, 8);
    glClear(GL_STENCIL_BUFFER_BIT);
    glEnable(GL_STENCIL_TEST);
    glBegin(GL_TRIANGLES);
    glVertex2f(-1, -1); glVertex2f(0, -1); glVertex2f(-1, 1);
    glVertex2f(0, -1); glVertex2f(0, 1); glVertex2f(1, -1);
    glEnd();
    GLubyte left = 0, right = 0;
    glReadPixels(1, 1, 1, 1, GL_STENCIL_INDEX, GL_UNSIGNED_BYTE, &left);
    glReadPixels(5, 1, 1, 1, GL_STENCIL_INDEX, GL_UNSIGNED_BYTE, &right);
    check("front stencil pixel", left, 7);
    check("back stencil pixel", right, 1);
    check("draw error", glGetError(), GL_NO_ERROR);

    CGLSetCurrentContext(NULL);
    CGLReleaseContext(context);
    CGLReleasePixelFormat(format);
    if (!failures)
        puts("PASS opengl_ati_separate_stencil");
    return failures != 0;
}
