/* SPDX-License-Identifier: GPL-3.0-only */

/*
 * An SVG document with a very long text is drawn completely or refused, and
 * either takes little time. macOS 26.7.3 draws all of these. Darling refuses
 * more than 2048 bytes of text without an element between them.
 */

#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <dlfcn.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef void *Document;
static Document (*from_provider)(CGDataProviderRef, CFDictionaryRef);
static void (*draw_document)(CGContextRef, Document);
static void (*release_document)(Document);

static double seconds(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return now.tv_sec + now.tv_nsec / 1e9;
}

/* The end of the text is at the right edge, so what is drawn is its last part. */
static bool check(const char *name, const char *doctype, const char *piece, int count, bool must_draw)
{
    const char *head = "<svg xmlns='http://www.w3.org/2000/svg' width='100' height='40'>"
        "<text x='100' y='30' font-size='20' text-anchor='end'>";
    const char *tail = "</text></svg>";
    size_t size = strlen(doctype) + strlen(head) + strlen(piece) * count + strlen(tail);
    char *svg = malloc(size + 1);
    char *end = stpcpy(stpcpy(svg, doctype), head);
    for (int i = 0; i < count; ++i) {
        end = stpcpy(end, piece);
    }
    strcpy(end, tail);

    double start = seconds();
    CFDataRef data = CFDataCreate(NULL, (const uint8_t *)svg, size);
    CGDataProviderRef provider = CGDataProviderCreateWithCFData(data);
    Document document = from_provider(provider, NULL);
    CGDataProviderRelease(provider);
    CFRelease(data);
    free(svg);

    static uint8_t pixels[100 * 40 * 4];
    memset(pixels, 0, sizeof(pixels));
    if (document) {
        CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
        CGContextRef context = CGBitmapContextCreate(pixels, 100, 40, 8, 400, space,
            kCGBitmapByteOrder32Big | kCGImageAlphaPremultipliedLast);
        CGColorSpaceRelease(space);
        draw_document(context, document);
        CGContextRelease(context);
        release_document(document);
    }
    double time = seconds() - start;
    int drawn = 0;
    for (size_t i = 3; i < sizeof(pixels); i += 4) {
        drawn += pixels[i] > 127;
    }
    bool good = document ? drawn > 100 : !must_draw;
    if (!must_draw && time > 1) {
        good = false;
    }
    printf("%s: %s: %s, %d pixels, %.0f ms\n", good ? "ok" : "FAIL", name,
        document ? "opened" : "refused", drawn, time * 1000);
    return good;
}

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    void *library = dlopen(
        "/System/Library/PrivateFrameworks/CoreSVG.framework/Versions/A/CoreSVG", RTLD_NOW);
    if (!library) {
        fprintf(stderr, "%s\n", dlerror());
        return 1;
    }
    from_provider = dlsym(library, "CGSVGDocumentCreateFromDataProvider");
    draw_document = dlsym(library, "CGContextDrawSVGDocument");
    release_document = dlsym(library, "CGSVGDocumentRelease");
    if (!from_provider || !draw_document || !release_document) {
        fprintf(stderr, "CoreSVG document API missing\n");
        return 1;
    }
    const char *entity = "<!DOCTYPE svg [<!ENTITY t 'mnmnmnmnmn'>]>";
    bool good = check("2048 bytes", "", "mn", 1024, true);
    good &= check("200 elements with 92 bytes", "",
        "<tspan>mnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmnmn"
        "</tspan>", 200, true);
    good &= check("2040 bytes from an entity", entity, "&t;", 204, true);
    good &= check("2050 bytes", "", "mn", 1025, false);
    good &= check("20000 bytes", "", "mn", 10000, false);
    good &= check("20000 bytes with comments", "", "mnmnmnmnmn<!-- -->", 2000, false);
    good &= check("20000 bytes with CDATA", "", "mnmnm<![CDATA[nmnmn]]>", 2000, false);
    good &= check("20000 bytes from an entity", entity, "&t;", 2000, false);
    good &= check("100000 bytes", "", "mn", 50000, false);
    puts(good ? "PASS" : "FAIL");
    return !good;
}
