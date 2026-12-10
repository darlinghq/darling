/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "darling-native-svg.h"

#include <librsvg/rsvg.h>
#include <libxml/parser.h>
#include <limits.h>
#include <locale.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

struct DarlingSVGRenderer {
    RsvgHandle *handle;
    DarlingSVGDimensions dimensions;
};

static double points(RsvgLength length, double reference)
{
    switch (length.unit) {
    case RSVG_UNIT_PERCENT: return length.length * reference;
    case RSVG_UNIT_IN: return length.length * 72.0;
    case RSVG_UNIT_CM: return length.length * (72.0 / 2.54);
    case RSVG_UNIT_MM: return length.length * (72.0 / 25.4);
    default: return length.length;
    }
}

/*
 * QUIRK: Explicit root dimensions take precedence over CSS, use 72 points
 * per inch, and retain the numerical value for em, ex, and pc. Percentages
 * use the corresponding viewBox dimension. macOS 26.7.3 reference,
 * tests/src/core-svg-document.c.
 */
static double root_dimension(xmlNodePtr root, const char *name, double reference,
    double computed, locale_t locale)
{
    xmlChar *text = xmlGetNoNsProp(root, BAD_CAST name);
    if (!text) {
        return computed;
    }
    char *unit;
    double value = strtod_l((const char *)text, &unit, locale);
    if (!isfinite(value) || unit == (char *)text) {
        value = computed;
    } else if (strcmp(unit, "%") == 0) {
        value *= reference / 100.0;
    } else if (strcmp(unit, "in") == 0) {
        value *= 72.0;
    } else if (strcmp(unit, "cm") == 0) {
        value *= 72.0 / 2.54;
    } else if (strcmp(unit, "mm") == 0) {
        value *= 72.0 / 25.4;
    }
    xmlFree(text);
    return value;
}

DarlingSVGRenderer *darling_svg_create(const uint8_t *bytes, uint32_t length)
{
    if (!bytes || length == 0 || length > INT_MAX) {
        return NULL;
    }
    xmlDocPtr xml = xmlReadMemory((const char *)bytes, (int)length, NULL, NULL,
        XML_PARSE_NONET | XML_PARSE_NOERROR | XML_PARSE_NOWARNING);
    xmlNodePtr root = xml ? xmlDocGetRootElement(xml) : NULL;
    if (!root || !xmlStrEqual(root->name, BAD_CAST "svg")) {
        xmlFreeDoc(xml);
        return NULL;
    }

    RsvgHandle *handle = rsvg_handle_new_from_data(bytes, length, NULL);
    if (!handle) {
        xmlFreeDoc(xml);
        return NULL;
    }
    DarlingSVGRenderer *renderer = malloc(sizeof(*renderer));
    if (!renderer) {
        g_object_unref(handle);
        xmlFreeDoc(xml);
        return NULL;
    }
    renderer->handle = handle;
    rsvg_handle_set_dpi(handle, 72.0);

    gboolean has_width = FALSE, has_height = FALSE;
    RsvgLength x = {0}, y = {0};
    RsvgRectangle box = {0};
    rsvg_handle_get_intrinsic_dimensions(handle, &has_width, &x, &has_height, &y, NULL, &box);
    locale_t locale = newlocale(LC_NUMERIC_MASK, "C", NULL);
    double width = has_width ? points(x, box.width) : box.width;
    double height = has_height ? points(y, box.height) : box.height;
    if (locale) {
        width = root_dimension(root, "width", box.width, width, locale);
        height = root_dimension(root, "height", box.height, height, locale);
        freelocale(locale);
    }
    renderer->dimensions = (DarlingSVGDimensions) {
        .width = width,
        .height = height
    };
    xmlFreeDoc(xml);
    return renderer;
}

void darling_svg_destroy(DarlingSVGRenderer *renderer)
{
    if (renderer) {
        g_object_unref(renderer->handle);
        free(renderer);
    }
}

void darling_svg_dimensions(DarlingSVGRenderer *renderer, DarlingSVGDimensions *dimensions)
{
    *dimensions = renderer->dimensions;
}

int darling_svg_render(DarlingSVGRenderer *renderer, double canvas_width, double canvas_height,
    uint32_t width, uint32_t height, uint8_t *pixels, uint32_t length)
{
    if (!renderer || !pixels || !isfinite(canvas_width) || !isfinite(canvas_height) ||
        canvas_width <= 0 || canvas_height <= 0 ||
        width == 0 || width >= 32768 || height == 0 || height >= 32768 ||
        (uint64_t)width * height * 4 > length) {
        return 0;
    }

    /* Cairo's premultiplied ARGB32 uses a native-endian word. Keep it on the
     * host side, then write a canonical RGBA byte stream for every guest. */
    cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(surface);
        return 0;
    }
    cairo_t *cr = cairo_create(surface);
    cairo_scale(cr, width / canvas_width, height / canvas_height);
    RsvgRectangle viewport = { .width = canvas_width, .height = canvas_height };
    int drawn = rsvg_handle_render_document(renderer->handle, cr, &viewport, NULL);
    cairo_destroy(cr);
    if (drawn) {
        cairo_surface_flush(surface);
        const uint8_t *data = cairo_image_surface_get_data(surface);
        size_t stride = cairo_image_surface_get_stride(surface);
        for (uint32_t y = 0; y < height; ++y) {
            const uint32_t *source = (const uint32_t *)(data + y * stride);
            for (uint32_t x = 0; x < width; ++x) {
                uint32_t argb = source[x];
                *pixels++ = argb >> 16;
                *pixels++ = argb >> 8;
                *pixels++ = argb;
                *pixels++ = argb >> 24;
            }
        }
    }
    cairo_surface_destroy(surface);
    return drawn;
}
