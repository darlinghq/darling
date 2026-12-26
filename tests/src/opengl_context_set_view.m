// Copyright (C) 2026 Lubos Dolezel
//
// -[NSOpenGLContext setView:] and -clearDrawable change the drawable of a context, not which context is
// current: a context current on this thread stays current, and draws to its new view.
#import <AppKit/AppKit.h>
#import <OpenGL/OpenGL.h>
#import <OpenGL/gl.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static BOOL current(NSOpenGLContext *context) {
    return [NSOpenGLContext currentContext] == context
        && CGLGetCurrentContext() == (CGLContextObj)[context CGLContextObj];
}

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSWindow *window = [[NSWindow alloc] initWithContentRect: NSMakeRect(100, 100, 64, 64)
                                                       styleMask: NSTitledWindowMask
                                                         backing: NSBackingStoreBuffered
                                                           defer: NO];
        [window orderFront: nil];
        NSOpenGLPixelFormatAttribute attributes[] = { NSOpenGLPFADoubleBuffer, 0 };
        NSOpenGLPixelFormat *format = [[NSOpenGLPixelFormat alloc] initWithAttributes: attributes];
        if (format == nil) {
            printf("SKIP: no pixel format\n");
            return 77;
        }
        NSOpenGLContext *context = [[NSOpenGLContext alloc] initWithFormat: format shareContext: nil];
        NSOpenGLContext *other = [[NSOpenGLContext alloc] initWithFormat: format shareContext: context];

        [context clearDrawable];
        [context makeCurrentContext];
        CHECK(current(context));
        [context setView: [window contentView]];
        CHECK(current(context));
        CHECK(glGetError() == GL_NO_ERROR);
        glClearColor(1, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        unsigned char pixel[4] = { 0 };
        glReadPixels(1, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
        CHECK(glGetError() == GL_NO_ERROR);
        CHECK(pixel[0] == 255 && pixel[1] == 0 && pixel[2] == 0);

        [context clearDrawable];
        CHECK(current(context));

        [other makeCurrentContext];
        [context setView: [window contentView]];
        CHECK(current(other));
        [context clearDrawable];
        CHECK(current(other));
        [NSOpenGLContext clearCurrentContext];
        [context setView: [window contentView]];
        CHECK([NSOpenGLContext currentContext] == nil);
        CHECK(CGLGetCurrentContext() == NULL);
        [context clearDrawable];

        printf(failures ? "FAILED\n" : "PASS\n");
        return failures ? 1 : 0;
    }
}
