// Copyright (C) 2027 Lubos Dolezel
#define GL_GLEXT_PROTOTYPES 1
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdio.h>
#include <stdint.h>

static int failures;
static const GLfloat triangle[] = { -1, -1, 1, -1, 0, 1 };

static void check(const char *label, unsigned got, unsigned expected) {
    if (got != expected) {
        printf("FAIL %s: got %#x, expected %#x\n", label, got, expected);
        failures++;
    }
}

static void pixel(const char *label, unsigned expected) {
    GLubyte rgba[4] = {0};
    glReadPixels(4, 3, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    check(label, rgba[0], expected);
    check("draw error", glGetError(), GL_NO_ERROR);
}

static void macro_draw(CGLContextObj cgl_ctx, GLuint vao);

int main(void) {
    const CGLPixelFormatAttribute attributes[] = { kCGLPFAColorSize, 24, 0 };
    CGLPixelFormatObj format;
    CGLContextObj ctx;
    GLint count;
    if (CGLChoosePixelFormat(attributes, &format, &count) || CGLCreateContext(format, NULL, &ctx)
        || CGLSetCurrentContext(ctx)) {
        puts("FAIL could not create legacy context");
        return 1;
    }
    GLuint fbo, texture;
    glGenFramebuffersEXT(1, &fbo);
    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, fbo);
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 8, 8, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, texture, 0);
    check("framebuffer", glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT), GL_FRAMEBUFFER_COMPLETE_EXT);
    glViewport(0, 0, 8, 8);
    glVertexPointer(2, GL_FLOAT, 0, triangle);
    glEnableClientState(GL_VERTEX_ARRAY);
    glColor3f(1, 0, 0);

    GLint type = 0;
    GLfloat ftype = 0;
    GLdouble dtype = 0;
    GLboolean btype = GL_FALSE;
    void *pointer = (void *) 1;
    glGetIntegerv(GL_ELEMENT_ARRAY_TYPE_APPLE, &type);
    glGetFloatv(GL_ELEMENT_ARRAY_TYPE_APPLE, &ftype);
    glGetDoublev(GL_ELEMENT_ARRAY_TYPE_APPLE, &dtype);
    glGetBooleanv(GL_ELEMENT_ARRAY_TYPE_APPLE, &btype);
    glGetPointerv(GL_ELEMENT_ARRAY_POINTER_APPLE, &pointer);
    check("initial type", type, GL_UNSIGNED_INT);
    check("initial float type", ftype, GL_UNSIGNED_INT);
    check("initial double type", dtype, GL_UNSIGNED_INT);
    check("initial boolean type", btype, GL_TRUE);
    check("initial NULL pointer", pointer == NULL, 1);
    check("initial enable", glIsEnabled(GL_ELEMENT_ARRAY_APPLE), GL_FALSE);
    glMultiDrawElementArrayAPPLE(0xffff, NULL, NULL, 0);
    check("disabled with an invalid mode", glGetError(), GL_INVALID_ENUM);
    glMultiDrawElementArrayAPPLE(GL_TRIANGLES, NULL, NULL, 0);
    check("disabled", glGetError(), GL_INVALID_OPERATION);
    glEnableClientState(GL_ELEMENT_ARRAY_APPLE);
    glElementPointerAPPLE(GL_FLOAT, triangle);
    check("invalid type", glGetError(), GL_INVALID_ENUM);
    glMultiDrawElementArrayAPPLE(0xffff, NULL, NULL, 0);
    check("invalid mode, no parts", glGetError(), GL_INVALID_ENUM);
    glDrawElementArrayAPPLE(0xffff, 0, -1);
    check("invalid mode before count", glGetError(), GL_INVALID_ENUM);
    glDrawElementArrayAPPLE(GL_TRIANGLES, 0, -1);
    check("negative count", glGetError(), GL_INVALID_VALUE);
    glDrawElementArrayAPPLE(GL_TRIANGLES, -1, 3);
    check("negative first", glGetError(), GL_INVALID_VALUE);
    glDrawRangeElementArrayAPPLE(GL_TRIANGLES, 0, 2, -1, 3);
    check("negative range first", glGetError(), GL_INVALID_VALUE);
    glDrawRangeElementArrayAPPLE(GL_TRIANGLES, 2, 0, 0, 3);
    check("inverted range", glGetError(), GL_INVALID_VALUE);
    glMultiDrawElementArrayAPPLE(GL_TRIANGLES, NULL, NULL, -1);
    check("negative primcount", glGetError(), GL_INVALID_VALUE);
    glMultiDrawRangeElementArrayAPPLE(GL_TRIANGLES, 2, 0, NULL, NULL, 0);
    check("inverted multi range", glGetError(), GL_INVALID_VALUE);
    glBegin(GL_POINTS);
    glElementPointerAPPLE(GL_UNSIGNED_BYTE, triangle);
    glEnd();
    check("element pointer during Begin", glGetError(), GL_INVALID_OPERATION);
    glBegin(GL_POINTS);
    glDrawElementArrayAPPLE(GL_POINTS, 0, 0);
    glEnd();
    check("element draw during Begin", glGetError(), GL_INVALID_OPERATION);
    glClear(GL_COLOR_BUFFER_BIT);
    glDrawElementArrayAPPLE(GL_TRIANGLES, 0, 0);
    pixel("zero count leaves framebuffer alone", 0);

    const GLubyte bytes[] = { 2, 0, 1, 2 };
    const GLushort shorts[] = { 2, 0, 1, 2 };
    const GLuint ints[] = { 2, 0, 1, 2 };
    const GLenum types[] = { GL_UNSIGNED_BYTE, GL_UNSIGNED_SHORT, GL_UNSIGNED_INT };
    const void *sources[] = { bytes, shorts, ints };
    const GLsizeiptr sizes[] = { sizeof(bytes), sizeof(shorts), sizeof(ints) };
    GLuint buffer;
    glGenBuffers(1, &buffer);
    for (unsigned i = 0; i < 3; i++) {
        glClear(GL_COLOR_BUFFER_BIT);
        glElementPointerAPPLE(types[i], sources[i]);
        glDrawElementArrayAPPLE(GL_TRIANGLES, 1, 3);
        pixel("client element array", 255);
        glClear(GL_COLOR_BUFFER_BIT);
        glElementPointerAPPLE(types[i], (const void *) (uintptr_t) sizes[i]);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffer);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizes[i] * 2, NULL, GL_STATIC_DRAW);
        glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, sizes[i], sizes[i], sources[i]);
        glDrawRangeElementArrayAPPLE(GL_TRIANGLES, 0, 2, 1, 3);
        pixel("element buffer offset", 255);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    }
    static const GLfloat interleaved[] = {-1, -1, 0, 1, -1, 0, 0, 1, 0};
    glInterleavedArrays(GL_V3F, 0, interleaved);
    check("interleaved arrays keep element enable", glIsEnabled(GL_ELEMENT_ARRAY_APPLE), GL_TRUE);
    glElementPointerAPPLE(GL_UNSIGNED_BYTE, bytes);
    const GLint first[] = { -1, 1, 1 };
    const GLsizei lengths[] = { 3, 0, 3 };
    glClear(GL_COLOR_BUFFER_BIT);
    glMultiDrawElementArrayAPPLE(GL_TRIANGLES, first, lengths, 3);
    pixel("multi draw with skipped parts", 255);
    glClear(GL_COLOR_BUFFER_BIT);
    glMultiDrawRangeElementArrayAPPLE(GL_TRIANGLES, 0, 2, first, lengths, 3);
    pixel("multi range with skipped parts", 255);

    GLuint vao = 0;
    glGenVertexArraysAPPLE(1, &vao);
    macro_draw(ctx, vao);
    check("restored default element enable", glIsEnabled(GL_ELEMENT_ARRAY_APPLE), GL_TRUE);
    glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
    glDisableClientState(GL_ELEMENT_ARRAY_APPLE);
    glPopClientAttrib();
    check("element enable after pop", glIsEnabled(GL_ELEMENT_ARRAY_APPLE), GL_TRUE);

    GLuint list = glGenLists(1);
    glNewList(list, GL_COMPILE);
    glDrawElementArrayAPPLE(GL_TRIANGLES, 1, 3);
    glEndList();
    glDisableClientState(GL_ELEMENT_ARRAY_APPLE);
    glClear(GL_COLOR_BUFFER_BIT);
    glCallList(list);
    pixel("display list with element array disabled", 255);
    glClear(GL_COLOR_BUFFER_BIT);
    glDrawElements(GL_TRIANGLES, 3, GL_UNSIGNED_BYTE, bytes + 1);
    pixel("ordinary DrawElements ignores Apple state", 255);
    CGLSetCurrentContext(NULL);
    CGLReleaseContext(ctx);
    CGLReleasePixelFormat(format);
    if (!failures)
        puts("PASS opengl_apple_element_array");
    return failures != 0;
}

#include <OpenGL/CGLMacro.h>

static void macro_draw(CGLContextObj cgl_ctx, GLuint vao) {
    glBindVertexArrayAPPLE(vao);
    check("fresh element enable", glIsEnabled(GL_ELEMENT_ARRAY_APPLE), GL_FALSE);
    const GLubyte order[] = { 0, 1, 2 };
    glVertexPointer(2, GL_FLOAT, 0, triangle);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_ELEMENT_ARRAY_APPLE);
    glElementPointerAPPLE(GL_UNSIGNED_BYTE, order);
    glClear(GL_COLOR_BUFFER_BIT);
    glDrawElementArrayAPPLE(GL_TRIANGLES, 0, 3);
    pixel("CGLMacro element draw", 255);
    glBindVertexArrayAPPLE(0);
}
