// Copyright (C) 2027 Lubos Dolezel

// GL_APPLE_rgb_422 routes Cr, Y and Cb into R, G and B, in every command that takes pixels. Errors, and the internal
// format GL_RGB_RAW_422_APPLE, as macOS 10.14.4, 26.7.3 and 27.3 have them (black-box observation).
#define GL_GLEXT_PROTOTYPES 1
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdio.h>
#include <string.h>

#include "opengl_apple_422_surface.h"

static int failures;
#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "FAIL %d: %s\n", __LINE__, #condition); \
    failures++; \
} } while (0)

static void checkTexture(GLenum target)
{
    static const GLubyte expected[] = {
        170, 23, 90, 255, 170, 111, 90, 255,
        204, 108, 72, 255, 204, 212, 72, 255
    };
    GLubyte pixels[sizeof expected] = { 0 };
    glGetTexImage(target, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    CHECK(glGetError() == GL_NO_ERROR);
    CHECK(memcmp(pixels, expected, sizeof expected) == 0);
}

static void checkType(GLenum type, GLenum target)
{
    GLushort words[] = { 0x175a, 0x6faa, 0x6c48, 0xd4cc };
    if (type == GL_UNSIGNED_SHORT_8_8_REV_APPLE)
        for (size_t i = 0; i < sizeof words / sizeof words[0]; i++)
            words[i] = (GLushort) (words[i] >> 8 | words[i] << 8);
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(target, texture);
    const GLint internal[] = { GL_RGB, GL_RGB8, GL_RGB_RAW_422_APPLE };
    for (size_t i = 0; i < sizeof internal / sizeof internal[0]; i++) {
        glTexImage2D(target, 0, internal[i], 4, 1, 0, GL_RGB_422_APPLE, type, words);
        CHECK(glGetError() == GL_NO_ERROR);
        checkTexture(target);
    }

    glTexImage2D(target, 0, GL_RGB8, 4, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexSubImage2D(target, 0, 0, 0, 4, 1, GL_RGB_422_APPLE, type, words);
    CHECK(glGetError() == GL_NO_ERROR);
    checkTexture(target);
    glTexSubImage2D(target, 0, 0, 0, 4, 1, GL_RGB_422_APPLE, GL_UNSIGNED_BYTE, words);
    CHECK(glGetError() == GL_INVALID_OPERATION);
    glTexSubImage2D(target, 0, 0, 0, 3, 1, GL_RGB_422_APPLE, type, words);
    CHECK(glGetError() == GL_INVALID_OPERATION);
    checkTexture(target);

    GLushort back[6] = { 0x7d7d, 0, 0, 0, 0, 0x7d7d };
    glGetTexImage(target, 0, GL_RGB_422_APPLE, type, back + 1);
    CHECK(glGetError() == GL_NO_ERROR);
    CHECK(memcmp(back + 1, words, sizeof words) == 0);
    CHECK(back[0] == 0x7d7d && back[5] == 0x7d7d);
#ifndef __ppc__
    IOSurfaceRef surface = make422Surface(words);
    CHECK(surface != NULL);
    if (surface) {
        CHECK(CGLTexImageIOSurface2D(CGLGetCurrentContext(), target, GL_RGB8, 4, 1,
                                    GL_RGB_422_APPLE, type, surface, 0) == kCGLNoError);
        checkTexture(target);
        CHECK(CGLTexImageIOSurface2D(CGLGetCurrentContext(), target, GL_RGBA8, 4, 1,
                                    GL_RGB_422_APPLE, type, surface, 0) == kCGLBadValue);
        CFRelease(surface);
    }
#endif
    glDeleteTextures(1, &texture);
}

static void checkOthers(GLenum type, int core)
{
    GLushort words[] = { 0x175a, 0x6faa, 0x6c48, 0xd4cc };
    if (type == GL_UNSIGNED_SHORT_8_8_REV_APPLE)
        for (size_t i = 0; i < sizeof words / sizeof words[0]; i++)
            words[i] = (GLushort) (words[i] >> 8 | words[i] << 8);
    GLuint textures[3], framebuffer;
    glGenTextures(3, textures);
    glBindTexture(GL_TEXTURE_3D, textures[0]);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_RGB_RAW_422_APPLE, 4, 1, 1, 0, GL_RGB_422_APPLE, type, NULL);
    glTexSubImage3D(GL_TEXTURE_3D, 0, 0, 0, 0, 4, 1, 1, GL_RGB_422_APPLE, type, words);
    CHECK(glGetError() == GL_NO_ERROR);
    checkTexture(GL_TEXTURE_3D);
    glBindTexture(GL_TEXTURE_1D, textures[1]);
    glTexImage1D(GL_TEXTURE_1D, 0, GL_RGB_RAW_422_APPLE, 4, 0, GL_RGB_422_APPLE, type, words);
    CHECK(glGetError() == GL_NO_ERROR);
    checkTexture(GL_TEXTURE_1D);

    // The internal format is a name for one of the sized ones, also for other formats and glCopyTexImage2D.
    static const GLubyte grey[4][4] = { { 9, 8, 7, 255 }, { 9, 8, 7, 255 }, { 9, 8, 7, 255 }, { 9, 8, 7, 255 } };
    GLubyte pixels[4][4];
    GLint value = 0;
    glBindTexture(GL_TEXTURE_2D, textures[2]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB_RAW_422_APPLE, 4, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, grey);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_INTERNAL_FORMAT, &value);
    CHECK(value == GL_RGB8);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    CHECK(glGetError() == GL_NO_ERROR);
    CHECK(memcmp(pixels, grey, sizeof grey) == 0);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 4, 1, 0, GL_RGB_422_APPLE, type, words);
    glGenFramebuffersEXT(1, &framebuffer);
    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, framebuffer);
    glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, textures[2], 0);
    CHECK(glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT) == GL_FRAMEBUFFER_COMPLETE_EXT);
    GLushort back[4] = { 0 };
    glReadPixels(0, 0, 4, 1, GL_RGB_422_APPLE, type, back);
    CHECK(glGetError() == GL_NO_ERROR);
    CHECK(memcmp(back, words, sizeof words) == 0);
    glReadPixels(0, 0, 3, 1, GL_RGB_422_APPLE, type, back);
    CHECK(glGetError() == GL_INVALID_OPERATION);
    if (!core) {
        glClear(GL_COLOR_BUFFER_BIT);
        glViewport(0, 0, 4, 1);
        glRasterPos2f(-1, -1);
        glDrawPixels(4, 1, GL_RGB_422_APPLE, type, words);
        CHECK(glGetError() == GL_NO_ERROR);
        checkTexture(GL_TEXTURE_2D);
    }
    GLuint copy;
    glGenTextures(1, &copy);
    glBindTexture(GL_TEXTURE_2D, copy);
    glCopyTexImage2D(GL_TEXTURE_2D, 0, GL_RGB_RAW_422_APPLE, 0, 0, 4, 1, 0);
    CHECK(glGetError() == GL_NO_ERROR);
    checkTexture(GL_TEXTURE_2D);
    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, 0);
    glDeleteFramebuffersEXT(1, &framebuffer);
    glDeleteTextures(1, &copy);
    glDeleteTextures(3, textures);
}

static int hasExtension(const char *name, int core)
{
#ifndef __ppc__
    if (core) {
        GLint count = 0;
        glGetIntegerv(GL_NUM_EXTENSIONS, &count);
        for (GLint i = 0; i < count; i++)
            if (strcmp((const char *) glGetStringi(GL_EXTENSIONS, (GLuint) i), name) == 0)
                return 1;
        return 0;
    }
#endif
    return strstr((const char *) glGetString(GL_EXTENSIONS), name) != NULL;
}

static void runProfile(int core)
{
    CGLPixelFormatAttribute attributes[] = { 0, 0, 0 };
    if (core) {
        attributes[0] = kCGLPFAOpenGLProfile;
        attributes[1] = (CGLPixelFormatAttribute) kCGLOGLPVersion_3_2_Core;
    }
    CGLPixelFormatObj format = NULL;
    CGLContextObj context = NULL;
    GLint screens = 0;
    CHECK(CGLChoosePixelFormat(attributes, &format, &screens) == kCGLNoError && format != NULL);
    if (!format)
        return;
    CHECK(CGLCreateContext(format, NULL, &context) == kCGLNoError && context != NULL);
    CGLReleasePixelFormat(format);
    if (!context)
        return;
    CHECK(CGLSetCurrentContext(context) == kCGLNoError);
    CHECK(hasExtension("GL_APPLE_rgb_422", core));
    CHECK(hasExtension("GL_APPLE_ycbcr_422", core) == !core);
    checkOthers(GL_UNSIGNED_SHORT_8_8_APPLE, core);
    checkOthers(GL_UNSIGNED_SHORT_8_8_REV_APPLE, core);
    checkType(GL_UNSIGNED_SHORT_8_8_APPLE, GL_TEXTURE_2D);
    checkType(GL_UNSIGNED_SHORT_8_8_REV_APPLE, GL_TEXTURE_RECTANGLE_ARB);
    CGLSetCurrentContext(NULL);
    CGLReleaseContext(context);
}

int main(void)
{
    runProfile(0);
#ifndef __ppc__
    runProfile(1);
#endif
    if (!failures)
        puts("PASS opengl_apple_rgb_422");
    return failures != 0;
}
