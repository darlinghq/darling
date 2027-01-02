// Copyright (C) 2027 Lubos Dolezel

// NSOpenGLPixelBuffer and the methods of NSOpenGLContext that take one work with the same pixel buffer objects as CGL.
#import <AppKit/AppKit.h>
#import <OpenGL/OpenGL.h>
#import <OpenGL/gl.h>
#include <stdio.h>

#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "FAIL %d: %s\n", __LINE__, #condition); \
    failed = 1; \
} } while (0)

int main(void)
{
    NSAutoreleasePool *pool = [NSAutoreleasePool new];
    int failed = 0;
    [NSApplication sharedApplication];
    NSOpenGLPixelFormatAttribute attributes[] = { NSOpenGLPFAPixelBuffer, NSOpenGLPFAColorSize, 24, 0 };
    NSOpenGLPixelFormat *format = [[NSOpenGLPixelFormat alloc] initWithAttributes: attributes];
    NSOpenGLContext *context = [[NSOpenGLContext alloc] initWithFormat: format shareContext: nil];
    NSOpenGLPixelBuffer *buffer = [[NSOpenGLPixelBuffer alloc] initWithTextureTarget: GL_TEXTURE_CUBE_MAP
        textureInternalFormat: GL_RGBA textureMaxMipMapLevel: 2 pixelsWide: 8 pixelsHigh: 8];
    CHECK(format && context && buffer);
    CHECK([buffer textureTarget] == GL_TEXTURE_CUBE_MAP);
    CHECK([buffer textureInternalFormat] == GL_RGBA);
    CHECK([buffer textureMaxMipMapLevel] == 2);
    CHECK([buffer pixelsWide] == 8 && [buffer pixelsHigh] == 8);

    CGLPBufferObj cglBuffer = [buffer CGLPBufferObj];
    NSOpenGLPixelBuffer *wrapper = [[NSOpenGLPixelBuffer alloc] initWithCGLPBufferObj: cglBuffer];
    CHECK([wrapper CGLPBufferObj] == cglBuffer);
    CHECK([wrapper pixelsWide] == 8);
    [wrapper release];

    // the pixel buffer takes the place of a view
    NSWindow *window = [[NSWindow alloc] initWithContentRect: NSMakeRect(50, 50, 64, 64) styleMask: NSTitledWindowMask
                                                     backing: NSBackingStoreBuffered defer: NO];
    [window orderFront: nil];
    [context setView: [window contentView]];
    [context makeCurrentContext];
    CHECK([context view] == [window contentView] && [context pixelBuffer] == nil);

    [context setPixelBuffer: buffer cubeMapFace: GL_TEXTURE_CUBE_MAP_NEGATIVE_Z mipMapLevel: 1 currentVirtualScreen: 0];
    CGLPBufferObj attached = NULL;
    GLenum face = 0;
    GLint level = -1;
    CHECK(CGLGetPBuffer([context CGLContextObj], &attached, &face, &level, NULL) == kCGLNoError);
    CHECK(attached && attached == cglBuffer);
    CHECK(face == GL_TEXTURE_CUBE_MAP_NEGATIVE_Z && level == 1);
    CHECK([context pixelBuffer] == buffer);
    CHECK([context view] == nil);
    [buffer release];
    CHECK([[context pixelBuffer] pixelsHigh] == 8);
    CHECK([context pixelBufferCubeMapFace] == GL_TEXTURE_CUBE_MAP_NEGATIVE_Z);
    CHECK([context pixelBufferMipMapLevel] == 1);

    [context makeCurrentContext];
    if (attached && CGLGetCurrentContext() == [context CGLContextObj]) {
        GLuint texture = 0;
        GLubyte data[4 * 4 * 4] = { 0 };
        glClearColor(0, 1, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_CUBE_MAP, texture);
        GLint drawBuffer = GL_FRONT;
        glGetIntegerv(GL_DRAW_BUFFER, &drawBuffer);
        [context setTextureImageToPixelBuffer: [context pixelBuffer] colorBuffer: drawBuffer];
        GLint width = 0, height = 0;
        glGetTexLevelParameteriv(GL_TEXTURE_CUBE_MAP_NEGATIVE_Z, 1, GL_TEXTURE_WIDTH, &width);
        glGetTexLevelParameteriv(GL_TEXTURE_CUBE_MAP_NEGATIVE_Z, 1, GL_TEXTURE_HEIGHT, &height);
        CHECK(width == 4 && height == 4);
        if (width == 4 && height == 4) {
            glGetTexImage(GL_TEXTURE_CUBE_MAP_NEGATIVE_Z, 1, GL_RGBA, GL_UNSIGNED_BYTE, data);
            CHECK(data[0] == 0 && data[1] == 255 && data[2] == 0);
        }
        CHECK(glGetError() == GL_NO_ERROR);
        glDeleteTextures(1, &texture);
    } else {
        CHECK(0);
    }

    [context clearDrawable];
    CHECK([context pixelBuffer] == nil);
    CHECK(CGLGetPBuffer([context CGLContextObj], &attached, NULL, NULL, NULL) == kCGLNoError);
    CHECK(attached == NULL);

    // and the other way round
    buffer = [[NSOpenGLPixelBuffer alloc] initWithTextureTarget: GL_TEXTURE_2D textureInternalFormat: GL_RGB
                                          textureMaxMipMapLevel: 0 pixelsWide: 16 pixelsHigh: 8];
    [context setPixelBuffer: buffer cubeMapFace: 0 mipMapLevel: 0 currentVirtualScreen: 0];
    CHECK([context pixelBuffer] == buffer && [context pixelBufferCubeMapFace] == 0);
    [context setView: [window contentView]];
    [context makeCurrentContext];
    CHECK([context pixelBuffer] == nil && [context view] == [window contentView]);
    [buffer release];
    [context clearDrawable];
    [window close];

    [NSOpenGLContext clearCurrentContext];
    [context release];
    [format release];
    [pool drain];
    if (!failed)
        puts("PASS opengl_pixel_buffer");
    return failed;
}
