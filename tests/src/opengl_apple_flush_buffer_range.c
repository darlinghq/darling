// Copyright (C) 2027 Lubos Dolezel
#define GL_GLEXT_PROTOTYPES 1
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdio.h>
#include <string.h>

#ifndef GL_UNIFORM_BUFFER
#define GL_UNIFORM_BUFFER 0x8A11
#endif
#ifndef GL_COPY_READ_BUFFER
#define GL_COPY_READ_BUFFER 0x8F36
#endif

static int failures;
static const GLfloat triangle[] = { -1, -1, 3, -1, -1, 3 };

static void check(const char *label, unsigned got, unsigned expected) {
    if (got != expected) {
        printf("FAIL %s: got %#x, expected %#x\n", label, got, expected);
        failures++;
    }
}

static void parameter(GLenum pname, GLint expected) {
    GLint value = -1;
    glGetBufferParameterivARB(GL_ARRAY_BUFFER, pname, &value);
    check("buffer parameter", value, expected);
}

int main(void) {
    const CGLPixelFormatAttribute attributes[] = { kCGLPFAColorSize, 24, 0 };
    CGLPixelFormatObj format;
    CGLContextObj context, shared;
    GLint count;
    if (CGLChoosePixelFormat(attributes, &format, &count) || CGLCreateContext(format, NULL, &context)
        || CGLCreateContext(format, context, &shared) || CGLSetCurrentContext(context)) {
        puts("FAIL could not create buffer contexts");
        return 1;
    }
    glBufferParameteriAPPLE(GL_ARRAY_BUFFER, GL_BUFFER_SERIALIZED_MODIFY_APPLE, 0);
    check("no buffer bound", glGetError(), GL_INVALID_OPERATION);
    glBufferParameteriAPPLE(GL_COPY_READ_BUFFER, GL_BUFFER_SERIALIZED_MODIFY_APPLE, 0);
    check("unsupported target", glGetError(), GL_INVALID_ENUM);
    const char *extensions = (const char *) glGetString(GL_EXTENSIONS);
    if (extensions && strstr(extensions, "GL_ARB_uniform_buffer_object")) {
        glBufferParameteriAPPLE(GL_UNIFORM_BUFFER, GL_BUFFER_SERIALIZED_MODIFY_APPLE, 0);
        check("uniform buffer target", glGetError(), GL_INVALID_OPERATION);
    }

    GLuint buffer;
    glGenBuffers(1, &buffer);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    parameter(GL_BUFFER_SERIALIZED_MODIFY_APPLE, GL_TRUE);
    parameter(GL_BUFFER_FLUSHING_UNMAP_APPLE, GL_TRUE);
    glBufferParameteriAPPLE(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, 0);
    check("unsupported parameter", glGetError(), GL_INVALID_ENUM);
    glBufferParameteriAPPLE(GL_ARRAY_BUFFER, GL_BUFFER_SERIALIZED_MODIFY_APPLE, -3);
    parameter(GL_BUFFER_SERIALIZED_MODIFY_APPLE, GL_TRUE);
    glBufferParameteriAPPLE(GL_ARRAY_BUFFER, GL_BUFFER_SERIALIZED_MODIFY_APPLE, GL_FALSE);
    glBufferParameteriAPPLE(GL_ARRAY_BUFFER, GL_BUFFER_FLUSHING_UNMAP_APPLE, GL_FALSE);
    glBufferData(GL_ARRAY_BUFFER, sizeof(triangle), NULL, GL_DYNAMIC_DRAW);
    parameter(GL_BUFFER_SERIALIZED_MODIFY_APPLE, GL_FALSE);
    parameter(GL_BUFFER_FLUSHING_UNMAP_APPLE, GL_FALSE);
    CGLSetCurrentContext(shared);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    parameter(GL_BUFFER_SERIALIZED_MODIFY_APPLE, GL_FALSE);
    CGLSetCurrentContext(context);

    glFlushMappedBufferRangeAPPLE(GL_ARRAY_BUFFER, 0, 0);
    check("unmapped buffer", glGetError(), GL_INVALID_OPERATION);
    void *mapping = glMapBufferARB(GL_ARRAY_BUFFER, GL_WRITE_ONLY);
    check("write map succeeds", mapping != NULL, 1);
    if (!mapping)
        return 1;
    parameter(GL_BUFFER_ACCESS, GL_WRITE_ONLY);
    void *pointer = NULL;
    glGetBufferPointerv(GL_ARRAY_BUFFER, GL_BUFFER_MAP_POINTER, &pointer);
    check("mapped pointer", pointer == mapping, 1);
    glMapBuffer(GL_ARRAY_BUFFER, GL_WRITE_ONLY);
    check("already mapped", glGetError(), GL_INVALID_OPERATION);
    glFlushMappedBufferRangeAPPLE(GL_COPY_READ_BUFFER, 0, 0);
    check("invalid flush target", glGetError(), GL_INVALID_ENUM);
    glFlushMappedBufferRangeAPPLE(GL_ARRAY_BUFFER, -1, 0);
    check("negative flush offset", glGetError(), GL_INVALID_VALUE);
    glFlushMappedBufferRangeAPPLE(GL_ARRAY_BUFFER, 0, -1);
    check("negative flush length", glGetError(), GL_INVALID_VALUE);
    glFlushMappedBufferRangeAPPLE(GL_ARRAY_BUFFER, sizeof(triangle), 1);
    check("flush past end", glGetError(), GL_INVALID_VALUE);
    glFlushMappedBufferRangeAPPLE(GL_ARRAY_BUFFER, sizeof(triangle), 0);
    check("zero length at end", glGetError(), GL_NO_ERROR);
    memcpy(mapping, triangle, sizeof(triangle));
    glFlushMappedBufferRangeAPPLE(GL_ARRAY_BUFFER, 0, 2 * sizeof(GLfloat));
    check("partial flush", glGetError(), GL_NO_ERROR);
    check("unmap", glUnmapBuffer(GL_ARRAY_BUFFER), GL_TRUE);

    GLuint fbo, texture;
    glGenFramebuffersEXT(1, &fbo);
    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, fbo);
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 8, 8, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, texture, 0);
    check("draw framebuffer", glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT), GL_FRAMEBUFFER_COMPLETE_EXT);
    glViewport(0, 0, 8, 8);
    glVertexPointer(2, GL_FLOAT, 0, NULL);
    glEnableClientState(GL_VERTEX_ARRAY);
    glColor3f(1, 0, 0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glSetFenceAPPLE(42);
    glFinishFenceAPPLE(42);
    GLubyte pixel[4] = {0};
    glReadPixels(4, 4, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    check("pixel from partially flushed buffer", pixel[0], 255);
    mapping = glMapBuffer(GL_ARRAY_BUFFER, GL_READ_ONLY);
    check("readonly map", mapping != NULL, 1);
    glBufferParameteriAPPLE(GL_ARRAY_BUFFER, GL_BUFFER_FLUSHING_UNMAP_APPLE, GL_TRUE);
    glFlushMappedBufferRangeAPPLE(GL_ARRAY_BUFFER, 0, sizeof(triangle));
    check("readonly flush", glGetError(), GL_NO_ERROR);
    check("readonly unmap", glUnmapBuffer(GL_ARRAY_BUFFER), GL_TRUE);

    glBegin(GL_POINTS);
    glBufferParameteriAPPLE(GL_ARRAY_BUFFER, GL_BUFFER_SERIALIZED_MODIFY_APPLE, GL_TRUE);
    glEnd();
    check("parameter in Begin", glGetError(), GL_INVALID_OPERATION);
    parameter(GL_BUFFER_SERIALIZED_MODIFY_APPLE, GL_FALSE);
    glDeleteBuffersARB(1, &buffer);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    parameter(GL_BUFFER_SERIALIZED_MODIFY_APPLE, GL_TRUE);
    parameter(GL_BUFFER_FLUSHING_UNMAP_APPLE, GL_TRUE);
    check("final error", glGetError(), GL_NO_ERROR);
    CGLSetCurrentContext(NULL);
    CGLReleaseContext(shared);
    CGLReleaseContext(context);
    CGLReleasePixelFormat(format);
    if (!failures)
        puts("PASS opengl_apple_flush_buffer_range");
    return failures != 0;
}
