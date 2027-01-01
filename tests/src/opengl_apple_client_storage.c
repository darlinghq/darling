// Copyright (C) 2027 Lubos Dolezel

// GL_APPLE_client_storage is client pixel store state, and the values of GL_APPLE_texture_range belong to the texture
// that is bound, for every context that shares it. Initial values and errors as on macOS 10.14.4, 26.7.3 and 27.3
// (black-box observation).
#define GL_GLEXT_PROTOTYPES 1
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "FAIL %d: %s\n", __LINE__, #condition); \
    failures++; \
} } while (0)

static void checkClientStorage(GLboolean expected)
{
    const GLenum name = GL_UNPACK_CLIENT_STORAGE_APPLE;
    GLboolean boolean = !expected;
    GLint integer = -1;
    GLfloat single = -1;
    GLdouble wide = -1;
    glGetBooleanv(name, &boolean);
    glGetIntegerv(name, &integer);
    glGetFloatv(name, &single);
    glGetDoublev(name, &wide);
    CHECK(glGetError() == GL_NO_ERROR);
    CHECK(boolean == expected && integer == expected && single == expected && wide == expected);
}

static void checkRange(void *expected, GLint length, GLint hint)
{
    void *pointer = (void *) 1;
    GLint size = -1, storage = -1;
    GLfloat floatHint = -1;
    glGetTexParameterPointervAPPLE(GL_TEXTURE_2D, GL_TEXTURE_RANGE_POINTER_APPLE, &pointer);
    glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_RANGE_LENGTH_APPLE, &size);
    glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_STORAGE_HINT_APPLE, &storage);
    glGetTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_STORAGE_HINT_APPLE, &floatHint);
    CHECK(glGetError() == GL_NO_ERROR);
    CHECK(pointer == expected && size == length && storage == hint && floatHint == hint);
}

static void checkTargets(void)
{
    static const GLenum targets[] = {
        GL_TEXTURE_1D, GL_TEXTURE_2D, GL_TEXTURE_3D, GL_TEXTURE_RECTANGLE_ARB, GL_TEXTURE_CUBE_MAP
    };
    static char memory[8];
    for (size_t i = 0; i < sizeof targets / sizeof targets[0]; i++) {
        for (int named = 0; named < 2; named++) {
            GLuint texture = 0;
            void *pointer = memory;
            GLint length = -1, hint = -1;
            if (named)
                glGenTextures(1, &texture);
            glBindTexture(targets[i], texture);
            glGetTexParameterPointervAPPLE(targets[i], GL_TEXTURE_RANGE_POINTER_APPLE, &pointer);
            glGetTexParameteriv(targets[i], GL_TEXTURE_RANGE_LENGTH_APPLE, &length);
            glGetTexParameteriv(targets[i], GL_TEXTURE_STORAGE_HINT_APPLE, &hint);
            CHECK(glGetError() == GL_NO_ERROR);
            CHECK(pointer == NULL && length == 0 && hint == GL_STORAGE_PRIVATE_APPLE);
            hint = GL_STORAGE_CACHED_APPLE;
            glTexParameteriv(targets[i], GL_TEXTURE_STORAGE_HINT_APPLE, &hint);
            glTextureRangeAPPLE(targets[i], (GLsizei) (i + 1), memory + i);
            glGetTexParameterPointervAPPLE(targets[i], GL_TEXTURE_RANGE_POINTER_APPLE, &pointer);
            glGetTexParameteriv(targets[i], GL_TEXTURE_RANGE_LENGTH_APPLE, &length);
            glGetTexParameteriv(targets[i], GL_TEXTURE_STORAGE_HINT_APPLE, &hint);
            CHECK(glGetError() == GL_NO_ERROR);
            CHECK(pointer == memory + i && length == (GLint) i + 1 && hint == GL_STORAGE_CACHED_APPLE);
            if (named) {
                glDeleteTextures(1, &texture);
                // the same name again is a new texture
                glBindTexture(targets[i], texture);
                glGetTexParameteriv(targets[i], GL_TEXTURE_RANGE_LENGTH_APPLE, &length);
                CHECK(length == 0);
                glDeleteTextures(1, &texture);
            }
        }
    }

    void *pointer = memory;
    GLint length = 9;
    glTextureRangeAPPLE(GL_TEXTURE_CUBE_MAP_POSITIVE_X, 1, memory);
    CHECK(glGetError() == GL_INVALID_ENUM);
    glTextureRangeAPPLE(GL_TEXTURE_2D, -1, memory);
    CHECK(glGetError() == GL_INVALID_VALUE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_STORAGE_HINT_APPLE, GL_NEAREST);
    CHECK(glGetError() == GL_INVALID_ENUM);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_RANGE_LENGTH_APPLE, 4);
    CHECK(glGetError() == GL_INVALID_ENUM);
    glGetTexParameterPointervAPPLE(GL_TEXTURE_2D, GL_TEXTURE_RANGE_LENGTH_APPLE, &pointer);
    CHECK(glGetError() == GL_INVALID_ENUM);
    glTextureRangeAPPLE(GL_TEXTURE_2D, 0, memory + 2);
    glGetTexParameterPointervAPPLE(GL_TEXTURE_2D, GL_TEXTURE_RANGE_POINTER_APPLE, &pointer);
    glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_RANGE_LENGTH_APPLE, &length);
    CHECK(pointer == memory + 2 && length == 0);
    glTextureRangeAPPLE(GL_TEXTURE_2D, 0, NULL);
    CHECK(glGetError() == GL_NO_ERROR);
}

static void checkStack(void)
{
    for (int i = 0; i < 16; i++) {
        glPixelStorei(GL_UNPACK_CLIENT_STORAGE_APPLE, i % 3 == 0);
        glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    }
    CHECK(glGetError() == GL_NO_ERROR);
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    CHECK(glGetError() == GL_STACK_OVERFLOW);
    for (int i = 15; i >= 0; i--) {
        glPopClientAttrib();
        checkClientStorage(i % 3 == 0);
    }
    glPopClientAttrib();
    CHECK(glGetError() == GL_STACK_UNDERFLOW);
    glPixelStorei(GL_UNPACK_CLIENT_STORAGE_APPLE, 5);
    checkClientStorage(GL_TRUE);
    glPixelStoref(GL_UNPACK_CLIENT_STORAGE_APPLE, 0.3f);
    checkClientStorage(GL_TRUE);
    glPixelStorei(GL_UNPACK_CLIENT_STORAGE_APPLE, GL_FALSE);
}

int main(void)
{
    CGLPixelFormatAttribute attributes[] = { 0 };
    CGLPixelFormatObj format = NULL;
    CGLContextObj first = NULL, other = NULL;
    GLint screens = 0;
    if (CGLChoosePixelFormat(attributes, &format, &screens) != kCGLNoError || !format ||
        CGLCreateContext(format, NULL, &first) != kCGLNoError ||
        CGLCreateContext(format, first, &other) != kCGLNoError ||
        CGLSetCurrentContext(first) != kCGLNoError)
        return 1;

    CHECK(strstr((const char *) glGetString(GL_EXTENSIONS), "GL_APPLE_texture_range") != NULL);
    CHECK(strstr((const char *) glGetString(GL_EXTENSIONS), "GL_APPLE_client_storage") != NULL);
    checkTargets();
    checkClientStorage(GL_FALSE);
    checkStack();
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    glPixelStoref(GL_UNPACK_CLIENT_STORAGE_APPLE, 1.0f);
    checkClientStorage(GL_TRUE);
    glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
    glPixelStorei(GL_UNPACK_CLIENT_STORAGE_APPLE, GL_FALSE);
    glPopClientAttrib();
    checkClientStorage(GL_FALSE);
    glPixelStorei(GL_UNPACK_CLIENT_STORAGE_APPLE, GL_TRUE);
    glPopClientAttrib();
    checkClientStorage(GL_FALSE);

    GLubyte pixels[] = { 31, 63, 127, 255 };
    GLuint texture[2];
    glGenTextures(2, texture);
    glBindTexture(GL_TEXTURE_2D, texture[0]);
    glTextureRangeAPPLE(GL_TEXTURE_2D, sizeof pixels, pixels);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_STORAGE_HINT_APPLE, GL_STORAGE_SHARED_APPLE);
    checkRange(pixels, sizeof pixels, GL_STORAGE_SHARED_APPLE);
    glPixelStorei(GL_UNPACK_CLIENT_STORAGE_APPLE, GL_TRUE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    GLubyte out[4] = { 0 };
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, out);
    CHECK(glGetError() == GL_NO_ERROR);
    CHECK(out[0] == pixels[0] && out[1] == pixels[1] && out[2] == pixels[2] && out[3] == pixels[3]);

    glBindTexture(GL_TEXTURE_2D, texture[1]);
    glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_STORAGE_HINT_APPLE, GL_STORAGE_CACHED_APPLE);
    checkRange(NULL, 0, GL_STORAGE_CACHED_APPLE);
    CHECK(CGLSetCurrentContext(other) == kCGLNoError);
    checkClientStorage(GL_FALSE);
    glBindTexture(GL_TEXTURE_2D, texture[0]);
    checkRange(pixels, sizeof pixels, GL_STORAGE_SHARED_APPLE);
    glTextureRangeAPPLE(GL_TEXTURE_2D, 0, NULL);
    CHECK(CGLSetCurrentContext(first) == kCGLNoError);
    checkClientStorage(GL_TRUE);
    glBindTexture(GL_TEXTURE_2D, texture[0]);
    checkRange(NULL, 0, GL_STORAGE_SHARED_APPLE);

    glDeleteTextures(2, texture);
    CGLSetCurrentContext(NULL);
    CGLReleaseContext(other);
    CGLReleaseContext(first);
    CGLReleasePixelFormat(format);
    if (!failures)
        puts("PASS opengl_apple_client_storage");
    return failures != 0;
}
