// Copyright (C) 2027 Lubos Dolezel
#define GL_GLEXT_PROTOTYPES 1
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdio.h>
#include <sys/time.h>

static int failures;

static void check(const char *label, unsigned got, unsigned expected) {
    if (got != expected) {
        printf("FAIL %s: got %#x, expected %#x\n", label, got, expected);
        failures++;
    }
}

static double seconds(void) {
    struct timeval now;
    gettimeofday(&now, NULL);
    return now.tv_sec + now.tv_usec / 1000000.0;
}

static void object(GLenum kind, GLuint name, GLenum expected_error) {
    check("test object result", glTestObjectAPPLE(kind, name), GL_TRUE);
    check("test object error", glGetError(), expected_error);
    glFinishObjectAPPLE(kind, name);
    check("finish object error", glGetError(), expected_error);
}

int main(void) {
    const CGLPixelFormatAttribute attributes[] = { kCGLPFAColorSize, 24, 0 };
    CGLPixelFormatObj format;
    CGLContextObj ctx, shared;
    GLint count;
    if (CGLChoosePixelFormat(attributes, &format, &count) || CGLCreateContext(format, NULL, &ctx)
        || CGLCreateContext(format, ctx, &shared) || CGLSetCurrentContext(ctx)) {
        puts("FAIL could not create fence contexts");
        return 1;
    }
    GLuint name = 0;
    glGenFencesAPPLE(-1, &name);
    check("negative gen count", glGetError(), GL_INVALID_VALUE);
    glDeleteFencesAPPLE(-1, &name);
    check("negative delete count", glGetError(), GL_INVALID_VALUE);
    glGenFencesAPPLE(1, &name);
    check("nonzero generated name", name != 0, 1);
    check("generated name is not a fence", glIsFenceAPPLE(name), GL_FALSE);
    check("unset test result", glTestFenceAPPLE(name), GL_TRUE);
    check("unset test error", glGetError(), GL_INVALID_OPERATION);
    glSetFenceAPPLE(0);
    check("zero can be a fence", glIsFenceAPPLE(0), GL_TRUE);
    glDeleteFencesAPPLE(1, &(GLuint) {0});
    check("delete ignores zero", glIsFenceAPPLE(0), GL_TRUE);
    glSetFenceAPPLE(777);
    check("arbitrary name can be a fence", glIsFenceAPPLE(777), GL_TRUE);

    GLuint texture, buffer, vao = 0, renderbuffer, framebuffer;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 512, 512, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glGenRenderbuffersEXT(1, &renderbuffer);
    glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, renderbuffer);
    glGenFramebuffersEXT(1, &framebuffer);
    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, framebuffer);
    glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, texture, 0);
    check("draw framebuffer", glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT), GL_FRAMEBUFFER_COMPLETE_EXT);
    glGenVertexArraysAPPLE(1, &vao);
    glBindVertexArrayAPPLE(vao);
    glGenBuffers(1, &buffer);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    static const GLfloat vertices[] = { -1, -1, 3, -1, -1, 3 };
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glVertexPointer(2, GL_FLOAT, 0, NULL);
    glEnableClientState(GL_VERTEX_ARRAY);
    glViewport(0, 0, 512, 512);
    glColor3f(1, 0, 0);
    for (unsigned i = 0; i < 80; i++)
        glDrawArrays(GL_TRIANGLES, 0, 3);
    glSetFenceAPPLE(name);
    check("draw and set error", glGetError(), GL_NO_ERROR);
    check("fence exists", glIsFenceAPPLE(name), GL_TRUE);
    double start = seconds();
    GLboolean ready;
    do {
        ready = glTestFenceAPPLE(name);
    } while (!ready && seconds() - start < 5);
    check("poll without explicit flush", ready, GL_TRUE);
    check("fence stays done", glTestFenceAPPLE(name), GL_TRUE);
    printf("poll completed in %.3f seconds\n", seconds() - start);
    glSetFenceAPPLE(name);
    glFinishFenceAPPLE(name);
    check("fence finished after replacement", glTestFenceAPPLE(name), GL_TRUE);

    object(GL_FENCE_APPLE, name, GL_NO_ERROR);
    object(GL_TEXTURE, texture, GL_NO_ERROR);
    object(GL_TEXTURE, 0, GL_NO_ERROR);
    object(GL_VERTEX_ARRAY, vao, GL_NO_ERROR);
    object(GL_VERTEX_ARRAY, 0, GL_NO_ERROR);
    object(GL_DRAW_PIXELS_APPLE, 999, GL_NO_ERROR);
    object(GL_BUFFER_OBJECT_APPLE, buffer, GL_NO_ERROR);
    object(GL_RENDERBUFFER_EXT, renderbuffer, GL_NO_ERROR);
    object(GL_TEXTURE_2D, texture, GL_INVALID_OPERATION);
    object(GL_TEXTURE, 999, GL_INVALID_OPERATION);
    object(GL_VERTEX_ARRAY, 999, GL_INVALID_OPERATION);
    object(GL_BUFFER_OBJECT_APPLE, 999, GL_INVALID_OPERATION);
    object(GL_RENDERBUFFER_EXT, 999, GL_INVALID_OPERATION);
    GLubyte pixel[4] = {0};
    glReadPixels(256, 256, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    check("fenced draw pixel", pixel[0], 255);

    glBegin(GL_POINTS);
    glSetFenceAPPLE(888);
    ready = glTestFenceAPPLE(name);
    glEnd();
    check("test in Begin result", ready, GL_TRUE);
    check("fence operation in Begin error", glGetError(), GL_INVALID_OPERATION);
    check("no fence set in Begin", glIsFenceAPPLE(888), GL_FALSE);
    CGLSetCurrentContext(shared);
    check("fence is context local", glIsFenceAPPLE(name), GL_FALSE);
    object(GL_FENCE_APPLE, name, GL_INVALID_OPERATION);
    CGLSetCurrentContext(ctx);
    glDeleteFencesAPPLE(1, &name);
    check("deleted fence", glIsFenceAPPLE(name), GL_FALSE);
    object(GL_FENCE_APPLE, name, GL_INVALID_OPERATION);

    CGLSetCurrentContext(NULL);
    CGLReleaseContext(shared);
    CGLReleaseContext(ctx);
    CGLReleasePixelFormat(format);
    if (!failures)
        puts("PASS opengl_apple_fence");
    return failures != 0;
}
