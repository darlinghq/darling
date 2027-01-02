// Copyright (C) 2027 Lubos Dolezel
#define GL_GLEXT_PROTOTYPES 1
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdio.h>
#include <string.h>

#define FORMAT_3DC 0x8837

static int failures;
static const GLubyte blocks[32] = {
    0x40, 0x20, 0, 0, 0, 0, 0, 0, 0xc0, 0xe0, 0, 0, 0, 0, 0, 0,
    0xc0, 0xe0, 0, 0, 0, 0, 0, 0, 0x40, 0x20, 0, 0, 0, 0, 0, 0,
};

static void check(const char *label, unsigned got, unsigned expected) {
    if (got != expected) {
        printf("FAIL %s: got %#x, expected %#x\n", label, got, expected);
        failures++;
    }
}

static void bytes(const GLubyte *got, const GLubyte *expected, unsigned size) {
    for (unsigned i = 0; i < size; i++) {
        if (got[i] != expected[i]) {
            printf("FAIL readback byte %u: got %#x, expected %#x\n", i, got[i], expected[i]);
            failures++;
            return;
        }
    }
}

static void sample(GLuint tex, GLubyte red, GLubyte alpha) {
    glBindTexture(GL_TEXTURE_2D, tex);
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
    glBegin(GL_TRIANGLES);
    glTexCoord2f(0.1f, 0.1f);
    glVertex2f(-1, -1); glVertex2f(3, -1); glVertex2f(-1, 3);
    glEnd();
    GLubyte value[4] = {0};
    glReadPixels(4, 4, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, value);
    check("sample luminance", value[0], red);
    check("sample green", value[1], red);
    check("sample blue", value[2], red);
    check("sample alpha", value[3], alpha);
    check("sample error", glGetError(), GL_NO_ERROR);
}

static void macro_buffer(CGLContextObj cgl_ctx, GLuint texture);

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
    const char *extensions = (const char *) glGetString(GL_EXTENSIONS);
    if (!extensions || !strstr(extensions, "GL_ATI_texture_compression_3dc")) {
        puts("SKIP GL_ATI_texture_compression_3dc absent");
        CGLSetCurrentContext(NULL);
        CGLReleaseContext(ctx);
        CGLReleasePixelFormat(format);
        return 0;
    }
    GLuint fbo, textures[2];
    glGenFramebuffersEXT(1, &fbo);
    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, fbo);
    glGenTextures(2, textures);
    glBindTexture(GL_TEXTURE_2D, textures[0]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 8, 8, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, textures[0], 0);
    check("draw framebuffer", glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT), GL_FRAMEBUFFER_COMPLETE_EXT);
    glViewport(0, 0, 8, 8);
    glBindTexture(GL_TEXTURE_2D, textures[1]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glCompressedTexImage2DARB(GL_TEXTURE_2D, 0, FORMAT_3DC, 3, 3, 0, 16, blocks);
    sample(textures[1], 0xc0, 0x40);
    GLint internal = 0;
    GLfloat finternal = 0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_INTERNAL_FORMAT, &internal);
    glGetTexLevelParameterfv(GL_TEXTURE_2D, 0, GL_TEXTURE_INTERNAL_FORMAT, &finternal);
    check("internal format integer", internal, FORMAT_3DC);
    check("internal format float", finternal, FORMAT_3DC);
    glCompressedTexImage2D(GL_TEXTURE_2D, 0, FORMAT_3DC, 5, 4, 0, 32, blocks);
    sample(textures[1], 0xc0, 0x40);
    GLubyte readback[34];
    memset(readback, 0x5a, sizeof(readback));
    glGetCompressedTexImageARB(GL_TEXTURE_2D, 0, readback + 1);
    bytes(readback + 1, blocks, 32);
    check("leading guard", readback[0], 0x5a);
    check("trailing guard", readback[33], 0x5a);
    glCompressedTexSubImage2DARB(GL_TEXTURE_2D, 0, 0, 0, 4, 4, FORMAT_3DC, 16, blocks + 16);
    sample(textures[1], 0x40, 0xc0);
    glCompressedTexImage2D(GL_TEXTURE_2D, 0, FORMAT_3DC, 4, 4, 0, 15, blocks);
    check("bad image size", glGetError(), GL_INVALID_VALUE);
    glCompressedTexImage2D(GL_TEXTURE_2D, 0, FORMAT_3DC, 4, 4, 0, -16, blocks);
    check("negative image size", glGetError(), GL_INVALID_VALUE);
    macro_buffer(ctx, textures[1]);

    CGLSetCurrentContext(NULL);
    CGLReleaseContext(ctx);
    CGLReleasePixelFormat(format);
    if (!failures)
        puts("PASS opengl_ati_3dc");
    return failures != 0;
}

#include <OpenGL/CGLMacro.h>

static void macro_buffer(CGLContextObj cgl_ctx, GLuint texture) {
    GLuint pbo;
    GLint binding = 0;
    GLubyte data[34];
    memset(data, 0x5a, sizeof(data));
    memcpy(data + 1, blocks, 32);
    glGenBuffersARB(1, &pbo);
    glBindBufferARB(GL_PIXEL_UNPACK_BUFFER, pbo);
    glBufferDataARB(GL_PIXEL_UNPACK_BUFFER, sizeof(data), data, GL_STATIC_DRAW);
    glCompressedTexImage2DARB(GL_TEXTURE_2D, 0, FORMAT_3DC, 5, 4, 0, 32, (void *) 1);
    glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &binding);
    check("unpack binding restored", binding, pbo);
    sample(texture, 0xc0, 0x40);
    glCompressedTexImage2D(GL_TEXTURE_2D, 0, FORMAT_3DC, 5, 4, 0, 32, (void *) 4);
    check("unpack beyond end", glGetError(), GL_INVALID_OPERATION);
    void *mapping = glMapBufferARB(GL_PIXEL_UNPACK_BUFFER, GL_READ_ONLY);
    check("unpack mapped", mapping != NULL, 1);
    glCompressedTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 4, 4, FORMAT_3DC, 16, (void *) 1);
    check("unpack mapped error", glGetError(), GL_INVALID_OPERATION);
    glUnmapBufferARB(GL_PIXEL_UNPACK_BUFFER);
    glBindBufferARB(GL_PIXEL_UNPACK_BUFFER, 0);

    glBindBufferARB(GL_PIXEL_PACK_BUFFER, pbo);
    memset(data, 0x5a, sizeof(data));
    glBufferDataARB(GL_PIXEL_PACK_BUFFER, sizeof(data), data, GL_STATIC_READ);
    glGetCompressedTexImageARB(GL_TEXTURE_2D, 0, (void *) 1);
    check("buffer readback error", glGetError(), GL_NO_ERROR);
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &binding);
    check("pack binding restored", binding, pbo);
    glGetBufferSubDataARB(GL_PIXEL_PACK_BUFFER, 0, sizeof(data), data);
    bytes(data + 1, blocks, 32);
    check("buffer leading guard", data[0], 0x5a);
    check("buffer trailing guard", data[33], 0x5a);
    glGetCompressedTexImage(GL_TEXTURE_2D, 0, (void *) 4);
    check("pack beyond end", glGetError(), GL_INVALID_OPERATION);
    glBindBufferARB(GL_PIXEL_PACK_BUFFER, 0);
    glDeleteBuffersARB(1, &pbo);
}
