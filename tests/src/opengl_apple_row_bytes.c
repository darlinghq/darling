// Copyright (C) 2027 Lubos Dolezel

// GL_APPLE_row_bytes supplies a byte pitch, also one that is not a whole number of pixels, in place of row length and
// alignment. What its text leaves open is tested as macOS 10.14.4, 26.7.3 and 27.3 do it (black-box observation).
#include <OpenGL/OpenGL.h>
#include <OpenGL/CGLMacro.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "FAIL %d: %s\n", __LINE__, #condition); \
    failures++; \
} } while (0)

static void transfer(CGLContextObj cgl_ctx, int withBuffer)
{
    CGL_MACRO_DECLARE_RENDERER();
    static const GLubyte rows[] = {
        11, 22, 33, 44, 55, 66, 0xee,
        77, 88, 99, 110, 121, 132, 0xee,
        143, 154, 165, 176, 187, 198, 0xee
    };
    GLubyte destination[sizeof rows + 1];
    memset(destination, 0xee, sizeof destination);
    GLuint texture = 0, buffers[2] = { 0 };
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    if (withBuffer) {
        glGenBuffers(2, buffers);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER, buffers[0]);
        glBufferData(GL_PIXEL_UNPACK_BUFFER, sizeof rows, rows, GL_STATIC_DRAW);
    }

    glPixelStorei(GL_UNPACK_ALIGNMENT, 8);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 9);
    glPixelStorei(GL_UNPACK_ROW_BYTES_APPLE, 7);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, 2, 3, 0, GL_RGB, GL_UNSIGNED_BYTE, withBuffer ? NULL : rows);
    CHECK(glGetError() == GL_NO_ERROR);
    GLint value = 0;
    glGetIntegerv(GL_UNPACK_ROW_BYTES_APPLE, &value);
    CHECK(value == 7);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &value);
    CHECK(value == 8);
    glGetIntegerv(GL_UNPACK_ROW_LENGTH, &value);
    CHECK(value == 9);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);

    if (withBuffer) {
        glBindBuffer(GL_PIXEL_PACK_BUFFER, buffers[1]);
        glBufferData(GL_PIXEL_PACK_BUFFER, sizeof destination, destination, GL_STREAM_READ);
    }
    glPixelStorei(GL_PACK_ALIGNMENT, 8);
    glPixelStorei(GL_PACK_ROW_BYTES_APPLE, 7);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGB, GL_UNSIGNED_BYTE, withBuffer ? (void *) 1 : destination + 1);
    CHECK(glGetError() == GL_NO_ERROR);
    if (withBuffer)
        glGetBufferSubData(GL_PIXEL_PACK_BUFFER, 0, sizeof destination, destination);
    CHECK(destination[0] == 0xee);
    CHECK(memcmp(destination + 1, rows, sizeof rows) == 0);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    glPixelStorei(GL_PACK_ROW_BYTES_APPLE, 0);
    glPixelStorei(GL_UNPACK_ROW_BYTES_APPLE, 0);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glDeleteBuffers(2, buffers);
    glDeleteTextures(1, &texture);
}

static GLubyte pattern(size_t i)
{
    return (GLubyte) (i * 37 + 5);
}

// The texels of a 2D or 3D RGBA texture against the source bytes at the given pitches
static void checkTexels(CGLContextObj cgl_ctx, GLenum target, int width, int height, int depth, int row, int image,
                        int line)
{
    CGL_MACRO_DECLARE_RENDERER();
    GLubyte out[256];
    glGetTexImage(target, 0, GL_RGBA, GL_UNSIGNED_BYTE, out);
    CHECK(glGetError() == GL_NO_ERROR);
    for (int z = 0, i = 0; z < depth; z++)
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width * 4; x++, i++)
                if (out[i] != pattern((size_t) (z * image + y * row + x))) {
                    fprintf(stderr, "FAIL %d: byte %d of row %d, image %d\n", line, x, y, z);
                    failures++;
                    return;
                }
}

static void others(CGLContextObj cgl_ctx)
{
    CGL_MACRO_DECLARE_RENDERER();
    GLubyte bytes[256];
    GLint value = -1;
    GLuint textures[3];
    for (size_t i = 0; i < sizeof bytes; i++)
        bytes[i] = pattern(i);
    CHECK(strstr((const char *) glGetString(GL_EXTENSIONS), "GL_APPLE_row_bytes") != NULL);
    glGetIntegerv(GL_UNPACK_ROW_BYTES_APPLE, &value);
    CHECK(value == 0);

    // whole pixels, shorter than the row, and neither
    static const int pitches[] = { 24, 8, 4, 22, 5 };
    glGenTextures(3, textures);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 7);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 8);
    for (size_t i = 0; i < sizeof pitches / sizeof pitches[0]; i++) {
        int pitch = pitches[i];
        glPixelStorei(GL_UNPACK_ROW_BYTES_APPLE, pitch);
        glBindTexture(GL_TEXTURE_2D, textures[0]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 3, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE, bytes);
        checkTexels(cgl_ctx, GL_TEXTURE_2D, 3, 4, 1, pitch, 0, __LINE__);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 3, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 3, 4, GL_RGBA, GL_UNSIGNED_BYTE, bytes);
        checkTexels(cgl_ctx, GL_TEXTURE_2D, 3, 4, 1, pitch, 0, __LINE__);
        glBindTexture(GL_TEXTURE_3D, textures[1]);
        glPixelStorei(GL_UNPACK_IMAGE_HEIGHT, 4);
        glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA8, 3, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, bytes);
        glPixelStorei(GL_UNPACK_IMAGE_HEIGHT, 0);
        checkTexels(cgl_ctx, GL_TEXTURE_3D, 3, 2, 2, pitch, 4 * pitch, __LINE__);
        glGetIntegerv(GL_UNPACK_ROW_LENGTH, &value);
        CHECK(value == 7);
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &value);
        CHECK(value == 8);
        // the packed 4:2:2 formats
        GLubyte rgba[2][2][4];
        static const GLushort black[2] = { 0x1080, 0x1080 }, white[2] = { 0xeb80, 0xeb80 };
        GLubyte rows[32] = { 0 };
        memcpy(rows, black, 4);
        memcpy(rows + (pitch < 8 ? 4 : pitch), white, 4);
        glPixelStorei(GL_UNPACK_ROW_BYTES_APPLE, pitch < 8 ? 4 : pitch);
        glBindTexture(GL_TEXTURE_2D, textures[2]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 2, 2, 0, GL_YCBCR_422_APPLE, GL_UNSIGNED_SHORT_8_8_APPLE, rows);
        glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        CHECK(glGetError() == GL_NO_ERROR);
        CHECK(rgba[0][0][0] < 3 && rgba[0][1][1] < 3 && rgba[1][0][0] > 252 && rgba[1][1][1] > 252);
    }

    // readbacks leave the bytes between the rows alone
    glPixelStorei(GL_UNPACK_ROW_BYTES_APPLE, 0);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glBindTexture(GL_TEXTURE_2D, textures[0]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 3, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, bytes);
    for (int pitch = 16; pitch < 19; pitch++) {
        GLubyte out[40];
        memset(out, 0xee, sizeof out);
        glPixelStorei(GL_PACK_ROW_BYTES_APPLE, pitch);
        glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, out);
        CHECK(glGetError() == GL_NO_ERROR);
        CHECK(memcmp(out, bytes, 12) == 0 && memcmp(out + pitch, bytes + 12, 12) == 0);
        CHECK(out[12] == 0xee && out[pitch - 1] == 0xee && out[pitch + 12] == 0xee);
    }
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    glPixelStorei(GL_PACK_ROW_BYTES_APPLE, 3);
    glPopClientAttrib();
    glGetIntegerv(GL_PACK_ROW_BYTES_APPLE, &value);
    CHECK(value == 18);
    glPixelStorei(GL_PACK_ROW_BYTES_APPLE, 0);

    glPixelStorei(GL_UNPACK_ROW_BYTES_APPLE, -1);
    CHECK(glGetError() == GL_INVALID_VALUE);
    glPixelStoref(GL_UNPACK_ROW_BYTES_APPLE, 16);
    CHECK(glGetError() == GL_INVALID_ENUM);
    glGetIntegerv(GL_UNPACK_ROW_BYTES_APPLE, &value);
    CHECK(value == 0);

    // a buffer object that ends before the last row
    for (int pitch = 16; pitch < 18; pitch++) {
        GLuint buffer;
        glGenBuffers(1, &buffer);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER, buffer);
        glBufferData(GL_PIXEL_UNPACK_BUFFER, pitch + 11, bytes, GL_STREAM_DRAW);
        glPixelStorei(GL_UNPACK_ROW_BYTES_APPLE, pitch);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 3, 2, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        CHECK(glGetError() == GL_INVALID_OPERATION);
        glPixelStorei(GL_UNPACK_ROW_BYTES_APPLE, 0);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
        glDeleteBuffers(1, &buffer);
    }
    glDeleteTextures(3, textures);
    CHECK(glGetError() == GL_NO_ERROR);
}

int main(void)
{
    CGLPixelFormatAttribute attributes[] = { 0 };
    CGLPixelFormatObj format = NULL;
    CGLContextObj context = NULL;
    GLint screens = 0;
    if (CGLChoosePixelFormat(attributes, &format, &screens) != kCGLNoError || !format ||
        CGLCreateContext(format, NULL, &context) != kCGLNoError || CGLSetCurrentContext(context) != kCGLNoError)
        return 1;
    others(context);
    transfer(context, 0);
    transfer(context, 1);
    CGLSetCurrentContext(NULL);
    CGLReleaseContext(context);
    CGLReleasePixelFormat(format);
    if (!failures)
        puts("PASS opengl_apple_row_bytes");
    return failures != 0;
}
