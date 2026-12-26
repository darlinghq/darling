// Copyright (C) 2026 Lubos Dolezel
//
// A CGL context has a default framebuffer before a drawable is attached to it: clearing it, flushing and finishing
// the commands and releasing the context all succeed.
#import <AppKit/AppKit.h>
#import <OpenGL/OpenGL.h>
#import <OpenGL/gl.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSOpenGLPixelFormatAttribute attributes[] = { NSOpenGLPFADoubleBuffer, 0 };
        NSOpenGLPixelFormat *format = [[NSOpenGLPixelFormat alloc] initWithAttributes: attributes];
        if (format == nil) {
            printf("SKIP: no pixel format\n");
            return 77;
        }
        NSOpenGLContext *context = [[NSOpenGLContext alloc] initWithFormat: format shareContext: nil];
        CHECK(context != nil);
        [context makeCurrentContext];

        glClearColor(1, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        glFlush();
        CHECK(glGetError() == GL_NO_ERROR);
        glClear(GL_COLOR_BUFFER_BIT);
        glFinish();
        CHECK(glGetError() == GL_NO_ERROR);
        glClear(GL_COLOR_BUFFER_BIT);
        [NSOpenGLContext clearCurrentContext];
        CHECK(CGLGetCurrentContext() == NULL);

        [context makeCurrentContext];
        glFlush();
        CHECK(glGetError() == GL_NO_ERROR);
        [NSOpenGLContext clearCurrentContext];

        printf(failures ? "FAILED\n" : "PASS\n");
        return failures ? 1 : 0;
    }
}
