// Copyright (C) 2027 Lubos Dolezel

#ifndef __ppc__
#include <OpenGL/CGLIOSurface.h>
#include <IOSurface/IOSurface.h>

static IOSurfaceRef make422Surface(const GLushort words[4])
{
    const CFStringRef keys[] = {
        kIOSurfaceWidth, kIOSurfaceHeight, kIOSurfaceBytesPerElement, kIOSurfaceBytesPerRow
    };
    const int sizes[] = { 4, 1, 2, 16 };
    CFNumberRef values[4];
    for (size_t i = 0; i < 4; i++)
        values[i] = CFNumberCreate(NULL, kCFNumberIntType, &sizes[i]);
    CFDictionaryRef properties = CFDictionaryCreate(NULL, (const void **) keys, (const void **) values, 4,
                                                    &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    for (size_t i = 0; i < 4; i++)
        CFRelease(values[i]);
    IOSurfaceRef surface = IOSurfaceCreate(properties);
    CFRelease(properties);
    if (!surface)
        return NULL;
    if (IOSurfaceLock(surface, 0, NULL) != kIOReturnSuccess) {
        CFRelease(surface);
        return NULL;
    }
    memcpy(IOSurfaceGetBaseAddress(surface), words, 4 * sizeof *words);
    IOSurfaceUnlock(surface, 0, NULL);
    return surface;
}
#endif
