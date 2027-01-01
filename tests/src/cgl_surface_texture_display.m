// Copyright (C) 2026 Lubos Dolezel
//
// A texture made from another context's drawable (_CGLTexImageDrawable, which
// aglSurfaceTexture uses) follows what the source draws also when the context
// that reads it is on another EGL display than the source. A second display is
// had by registering a second X connection before the reader's pixel format is
// chosen.
#import <AppKit/AppKit.h>
#import <OpenGL/CGLInternal.h>
#import <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <dlfcn.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static void clear(NSOpenGLContext *source, float red, float green)
{
    [source makeCurrentContext];
    glClearColor(red, green, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glFlush();
}

// The first pixel of the texture, bound again in the reader, is this color.
static void expect(CGLContextObj reader, GLuint texture, int red, int green, const char *what)
{
    static unsigned char pixels[64 * 64 * 4];
    CHECK(CGLSetCurrentContext(reader) == kCGLNoError);
    glBindTexture(GL_TEXTURE_RECTANGLE_ARB, texture);
    pixels[0] = pixels[1] = 7;
    glGetTexImage(GL_TEXTURE_RECTANGLE_ARB, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    printf("%s: %d %d\n", what, pixels[0], pixels[1]);
    CHECK(pixels[0] == red && pixels[1] == green);
    CHECK(glGetError() == GL_NO_ERROR);
}

static GLuint tie(CGLContextObj reader, CGLContextObj source)
{
    CHECK(CGLSetCurrentContext(reader) == kCGLNoError);
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_RECTANGLE_ARB, texture);
    CHECK(_CGLTexImageDrawable(reader, GL_TEXTURE_RECTANGLE_ARB, GL_RGBA, source) == kCGLNoError);
    return texture;
}

static NSWindow *makeWindow(CGFloat x)
{
    NSWindow *window = [[NSWindow alloc] initWithContentRect: NSMakeRect(x, 100, 64, 64)
                                                   styleMask: NSBorderlessWindowMask
                                                     backing: NSBackingStoreBuffered
                                                       defer: NO];
    [window orderFront: nil];
    return window;
}

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    [NSApplication sharedApplication];
    NSWindow *shown = makeWindow(100), *other = makeWindow(300);
    [[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.5]];

    NSOpenGLPixelFormatAttribute attributes[] = { NSOpenGLPFADoubleBuffer, 0 };
    NSOpenGLPixelFormat *format = [[NSOpenGLPixelFormat alloc] initWithAttributes: attributes];
    NSOpenGLView *view = [[NSOpenGLView alloc] initWithFrame: NSMakeRect(0, 0, 64, 64) pixelFormat: format];
    [shown setContentView: view];
    NSOpenGLContext *source = [view openGLContext];
    [source makeCurrentContext];
    [[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.5]];

    CGLContextObj sameDisplay = NULL, otherDisplay = NULL;
    CHECK(CGLCreateContext([format CGLPixelFormatObj], NULL, &sameDisplay) == kCGLNoError);

    void *x11 = dlopen("/usr/lib/native/libX11.dylib", RTLD_NOW);
    void *(*openDisplay)(const char *) = x11 ? (void *(*)(const char *)) dlsym(x11, "XOpenDisplay") : NULL;
    void *connection = openDisplay ? openDisplay(NULL) : NULL;
    if (connection == NULL || CGLRegisterNativeDisplay(connection) != kCGLNoError) {
        printf("SKIP: no second X display\n");
        return 0;
    }
    const CGLPixelFormatAttribute secondAttributes[] = { kCGLPFAAccelerated, 0 };
    CGLPixelFormatObj otherFormat = NULL;
    GLint screens = 0;
    CHECK(CGLChoosePixelFormat(secondAttributes, &otherFormat, &screens) == kCGLNoError);
    CHECK(CGLCreateContext(otherFormat, NULL, &otherDisplay) == kCGLNoError);
    if (sameDisplay && otherDisplay) {
        clear(source, 1, 0);
        GLuint near = tie(sameDisplay, [source CGLContextObj]);
        clear(source, 0, 1);
        expect(sameDisplay, near, 0, 255, "same display, before the other reader");
        GLuint far = tie(otherDisplay, [source CGLContextObj]);
        expect(otherDisplay, far, 0, 255, "other display, as tied");
        for (int frame = 0; frame < 3; frame++) {
            int red = frame & 1 ? 0 : 255;
            clear(source, red / 255.0f, 1 - red / 255.0f);
            expect(otherDisplay, far, red, 255 - red, "other display");
            expect(sameDisplay, near, red, 255 - red, "same display");
        }
        CGLSetCurrentContext(NULL);
    }
    printf("cgl surface texture display: %s\n", failures ? "FAIL" : "PASS");
    [pool release];
    return failures != 0;
}
