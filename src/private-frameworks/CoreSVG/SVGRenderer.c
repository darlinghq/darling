/* SPDX-License-Identifier: GPL-3.0-only */

#include "SVGRenderer.h"

#include <elfcalls.h>
#include <pthread.h>
#include <stdlib.h>

extern struct elf_calls *_elfcalls;

static struct {
    __typeof__(darling_svg_create) *create;
    __typeof__(darling_svg_destroy) *destroy;
    __typeof__(darling_svg_dimensions) *dimensions;
    __typeof__(darling_svg_contains_wide_gamut) *contains_wide_gamut;
    __typeof__(darling_svg_layer_bounds) *layer_bounds;
    __typeof__(darling_svg_render) *render;
} host;

static pthread_once_t backend_once = PTHREAD_ONCE_INIT;

static void load_backend(void)
{
    if (!_elfcalls || !_elfcalls->dlopen || !_elfcalls->dlsym || !_elfcalls->dlclose) {
        return;
    }
    void *library = _elfcalls->dlopen("libdarling-svg.so");
    if (!library) {
        return;
    }
    host.destroy = _elfcalls->dlsym(library, "darling_svg_destroy");
    host.dimensions = _elfcalls->dlsym(library, "darling_svg_dimensions");
    host.render = _elfcalls->dlsym(library, "darling_svg_render");
    if (host.destroy && host.dimensions && host.render) {
        host.create = _elfcalls->dlsym(library, "darling_svg_create");
        host.contains_wide_gamut = _elfcalls->dlsym(library, "darling_svg_contains_wide_gamut");
        host.layer_bounds = _elfcalls->dlsym(library, "darling_svg_layer_bounds");
    }
    if (!host.create) {
        _elfcalls->dlclose(library);
    }
}

DarlingSVGRenderer *svg_renderer_create(const void *bytes, uint32_t length)
{
    pthread_once(&backend_once, load_backend);
    return host.create ? host.create(bytes, length) : NULL;
}

void svg_renderer_destroy(DarlingSVGRenderer *renderer)
{
    if (renderer) {
        host.destroy(renderer);
    }
}

void svg_renderer_dimensions(DarlingSVGRenderer *renderer, DarlingSVGDimensions *dimensions)
{
    host.dimensions(renderer, dimensions);
}

bool svg_renderer_contains_wide_gamut(DarlingSVGRenderer *renderer)
{
    return host.contains_wide_gamut && host.contains_wide_gamut(renderer);
}

CGRect svg_renderer_layer_bounds(DarlingSVGRenderer *renderer, const char *fragment)
{
    DarlingSVGRectangle bounds;
    if (!host.layer_bounds || !host.layer_bounds(renderer, fragment, &bounds)) {
        return CGRectNull;
    }
    return CGRectMake(bounds.x, bounds.y, bounds.width, bounds.height);
}

static void release_pixels(void *info, const void *bytes, size_t length)
{
    (void)info;
    (void)length;
    free((void *)bytes);
}

CGImageRef svg_renderer_image(DarlingSVGRenderer *renderer, CGSize canvas, uint32_t width, uint32_t height)
{
    uint32_t stride = width * 4;
    uint32_t length = stride * height;
    uint8_t *pixels = malloc(length);
    if (!pixels) {
        return NULL;
    }
    if (!host.render(renderer, canvas.width, canvas.height, width, height, pixels, length)) {
        free(pixels);
        return NULL;
    }

    CGDataProviderRef provider = CGDataProviderCreateWithData(NULL, pixels, length, release_pixels);
    if (!provider) {
        free(pixels);
        return NULL;
    }
    CGColorSpaceRef color_space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGImageRef image = NULL;
    if (color_space) {
        image = CGImageCreate(width, height, 8, 32, stride, color_space,
            kCGBitmapByteOrder32Big | kCGImageAlphaPremultipliedLast,
            provider, NULL, true, kCGRenderingIntentDefault);
        CGColorSpaceRelease(color_space);
    }
    CGDataProviderRelease(provider);
    return image;
}
