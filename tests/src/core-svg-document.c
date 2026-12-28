/* SPDX-License-Identifier: GPL-3.0-only */

#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <dlfcn.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

typedef void *Document;
static Document (*from_provider)(CGDataProviderRef, CFDictionaryRef);
static CGSize (*canvas_size)(Document);
static bool (*contains_wide_gamut)(Document);
static void (*draw_document)(CGContextRef, Document);
static void (*release_document)(Document);

static Document open_svg(const char *text)
{
    CFDataRef data = CFDataCreate(NULL, (const uint8_t *)text, strlen(text));
    CGDataProviderRef provider = CGDataProviderCreateWithCFData(data);
    Document document = from_provider(provider, NULL);
    CGDataProviderRelease(provider);
    CFRelease(data);
    return document;
}

static bool check_size(const char *svg, double width, double height)
{
    Document document = open_svg(svg);
    if (!document) {
        fprintf(stderr, "SVG failed to load: %s\n", svg);
        return false;
    }
    CGSize size = canvas_size(document);
    release_document(document);
    if (fabs(size.width - width) > 0.0001 || fabs(size.height - height) > 0.0001) {
        fprintf(stderr, "canvas %g x %g, expected %g x %g\n",
            (double)size.width, (double)size.height, width, height);
        return false;
    }
    return true;
}

static bool check_render(void)
{
    const char *svg =
        "<svg xmlns='http://www.w3.org/2000/svg' width='12' height='9'>"
        "<rect width='12' height='4' fill='#ff0000'/>"
        "<rect y='4' width='12' height='5' fill='#0408fa' fill-opacity='0.5'/>"
        "</svg>";
    Document document = open_svg(svg);
    if (!document) {
        fprintf(stderr, "render SVG failed to load\n");
        return false;
    }

    uint8_t pixels[24 * 18 * 4] = {0};
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(pixels, 24, 18, 8, 24 * 4, space,
        kCGBitmapByteOrder32Big | kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(space);
    if (!context) {
        release_document(document);
        return false;
    }
    CGContextScaleCTM(context, 2, 2);
    draw_document(context, document);
    CGContextRelease(context);
    release_document(document);
    const uint8_t *top = &pixels[24 * 4 + 8];
    const uint8_t *bottom = &pixels[16 * 24 * 4 + 8];
    bool good = top[0] == 255 && top[1] == 0 && top[2] == 0 && top[3] == 255 &&
        bottom[0] == 2 && bottom[1] == 4 && bottom[2] == 125 && bottom[3] == 128;
    if (!good) {
        fprintf(stderr, "top %u,%u,%u,%u bottom %u,%u,%u,%u\n",
            top[0], top[1], top[2], top[3], bottom[0], bottom[1], bottom[2], bottom[3]);
    }
    return good;
}

/* QUIRK: see complete_dimensions() in src/startup/mldr/host-svg/renderer.c. */
static bool check_incomplete_sizes(void)
{
    const struct { const char *attributes; double width, height; } cases[] = {
        { "", 90, 50 },
        { "width='60'", 60, 50 },
        { "height='60'", 90, 60 },
        { "width='0' height='0'", 90, 50 },
        { "width='-5' height='70'", 90, 70 },
        { "width='50%' height='50%'", 90, 50 },
        { "width='auto' height='auto'", 90, 50 },
        { "width='0' height='0' viewBox='0 0 30 20'", 30, 20 },
        { "width='-5' height='-6' viewBox='0 0 30 20'", 30, 20 },
        { "width='0' height='50' viewBox='0 0 30 20'", 30, 50 },
        { "width='50' height='-6' viewBox='0 0 30 20'", 50, 20 },
        { "width='60' viewBox='0 0 30 20'", 60, 20 },
    };
    bool good = true;
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        char svg[512];
        snprintf(svg, sizeof(svg), "<svg xmlns='http://www.w3.org/2000/svg' %s><rect x='10' y='20' "
            "width='80' height='40' stroke='red' stroke-width='10'/></svg>", cases[i].attributes);
        if (!check_size(svg, cases[i].width, cases[i].height)) {
            fprintf(stderr, "with %s\n", cases[i].attributes);
            good = false;
        }
    }
    return good;
}

/* The bounds of the shapes start at the origin of the canvas. */
static bool check_offset_render(const char *attributes, int pixel_width)
{
    char svg[512];
    snprintf(svg, sizeof(svg), "<svg xmlns='http://www.w3.org/2000/svg' %s>"
        "<rect x='10' y='20' width='6' height='4' fill='red'/>"
        "<rect x='16' y='20' width='6' height='4' fill='blue'/></svg>", attributes);
    Document document = open_svg(svg);
    if (!document) {
        fprintf(stderr, "offset SVG failed to load\n");
        return false;
    }
    uint8_t pixels[24 * 8 * 4] = {0};
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(pixels, 24, 8, 8, 24 * 4, space,
        kCGBitmapByteOrder32Big | kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(space);
    CGContextScaleCTM(context, 2, 2);
    draw_document(context, document);
    CGContextRelease(context);
    release_document(document);
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < pixel_width; ++x) {
            const uint8_t *pixel = &pixels[(y * 24 + x) * 4];
            if (pixel[0] != (x < 12 ? 255 : 0) || pixel[2] != (x < 12 ? 0 : 255) || pixel[3] != 255) {
                fprintf(stderr, "offset pixel %d,%d is %u,%u,%u,%u\n",
                    x, y, pixel[0], pixel[1], pixel[2], pixel[3]);
                return false;
            }
        }
    }
    return true;
}

static bool check_gamut(void)
{
    const struct { const char *content; bool wide; } cases[] = {
        { "<rect width='12' height='9' fill='red'/>", false },
        { "<rect width='12' height='9' fill='color(display-p3 .5 .5 .5)'/>", true },
        { "<rect width='12' height='9' style='fill:CoLoR(DISPLAY-P3 1 0 0)'/>", true },
        { "<rect width='12' height='9' fill='color(display-p3 1 0)'/>", false },
        { "<rect width='12' height='9' fill='color(rec2020 1 0 0)'/>", false },
        { "<metadata>color(display-p3 1 0 0)</metadata>", false },
        { "<defs><linearGradient id='g'><stop stop-color='color(display-p3 1 0 0)'/>"
          "</linearGradient></defs><rect width='12' height='9'/>", false },
        { "<defs><linearGradient id='g'><stop stop-color='color(display-p3 1 0 0)'/>"
          "</linearGradient></defs><rect width='12' height='9' fill='url(#g)'/>", true },
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        char svg[512];
        snprintf(svg, sizeof(svg), "<svg xmlns='http://www.w3.org/2000/svg' width='12' height='9'>"
            "%s</svg>", cases[i].content);
        Document document = open_svg(svg);
        if (!document) {
            fprintf(stderr, "gamut test %zu failed to load\n", i);
            return false;
        }
        bool wide = contains_wide_gamut(document);
        release_document(document);
        if (wide != cases[i].wide) {
            fprintf(stderr, "gamut test %zu reported %d, expected %d\n", i, wide, cases[i].wide);
            return false;
        }
    }
    return true;
}

int main(void)
{
    void *library = dlopen(
        "/System/Library/PrivateFrameworks/CoreSVG.framework/Versions/A/CoreSVG", RTLD_NOW);
    if (!library) {
        fprintf(stderr, "%s\n", dlerror());
        return 1;
    }
    from_provider = dlsym(library, "CGSVGDocumentCreateFromDataProvider");
    canvas_size = dlsym(library, "CGSVGDocumentGetCanvasSize");
    contains_wide_gamut = dlsym(library, "CGSVGDocumentContainsWideGamutContent");
    draw_document = dlsym(library, "CGContextDrawSVGDocument");
    release_document = dlsym(library, "CGSVGDocumentRelease");
    if (!from_provider || !canvas_size || !contains_wide_gamut || !draw_document || !release_document) {
        fprintf(stderr, "CoreSVG document API missing\n");
        return 1;
    }
    if (!check_size("<svg width='12.5' height='3.25'/>", 12.5, 3.25) ||
        !check_size("<svg viewBox='10 20 30.5 40.25'/>", 30.5, 40.25) ||
        !check_size("<svg viewBox='0 0 42 17' width='50%' height='50%'/>", 21, 8.5) ||
        !check_size("<svg width='2in' height='25.4mm'/>", 144, 72) ||
        !check_size("<svg width='2pt' height='2pc'/>", 2, 2) ||
        !check_size("<svg width='20' height='10' style='width:32px;height:7px'/>", 20, 10) ||
        !check_size("<svg width='15'/>", 15, 0) ||
        !check_size("<svg/>", 0, 0) ||
        open_svg("<svg><g/>") || open_svg("<html/>") || !check_render() || !check_gamut() ||
        !check_incomplete_sizes() || !check_offset_render("", 24) ||
        !check_offset_render("width='9'", 18)) {
        return 1;
    }
    puts("PASS: CoreSVG document geometry, gamut, and premultiplied RGBA rendering");
    return 0;
}
