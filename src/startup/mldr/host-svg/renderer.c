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
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

struct DarlingSVGRenderer {
    RsvgHandle *handle;
    DarlingSVGDimensions dimensions;
    /* The point of the document at the origin of the canvas. */
    double origin_x;
    double origin_y;
    int contains_wide_gamut;
};

#define CSS_NUMBER "[+-]?(?:[0-9]*\\.[0-9]+|[0-9]+)(?:e[+-]?[0-9]+)?%?"

static const char *const paint_properties[] = {
    "fill", "stroke", "color", "stop-color", "flood-color", "lighting-color"
};

struct GamutScan {
    GHashTable *ids;
    GHashTable *references;
    GQueue pending;
    GRegex *p3;
    GRegex *url;
};

static void queue_reference(struct GamutScan *scan, const char *id)
{
    xmlNodePtr node = g_hash_table_lookup(scan->ids, id);
    if (node && g_hash_table_add(scan->references, node)) {
        g_queue_push_tail(&scan->pending, node);
    }
}

static void index_ids(struct GamutScan *scan, xmlNodePtr node)
{
    for (; node; node = node->next) {
        if (node->type != XML_ELEMENT_NODE) {
            continue;
        }
        xmlChar *id = xmlGetNoNsProp(node, BAD_CAST "id");
        if (id) {
            g_hash_table_insert(scan->ids, id, node);
        }
        index_ids(scan, node->children);
    }
}

static bool scan_paint(struct GamutScan *scan, const char *value)
{
    if (g_regex_match(scan->p3, value, 0, NULL)) {
        return true;
    }
    GMatchInfo *match = NULL;
    if (g_regex_match(scan->url, value, 0, &match)) {
        char *id = g_match_info_fetch(match, 2);
        queue_reference(scan, id);
        g_free(id);
    }
    g_match_info_free(match);
    return false;
}

static bool scan_paints(struct GamutScan *scan, xmlNodePtr node)
{
    const char *inline_paints[G_N_ELEMENTS(paint_properties)] = {0};
    xmlChar *style = xmlGetNoNsProp(node, BAD_CAST "style");
    g_auto(GStrv) declarations = style ? g_strsplit((const char *)style, ";", -1) : NULL;
    xmlFree(style);
    for (char **decl = declarations; decl && *decl; ++decl) {
        char *colon = strchr(*decl, ':');
        if (!colon) {
            continue;
        }
        *colon = '\0';
        const char *property = g_strstrip(*decl);
        for (size_t i = 0; i < G_N_ELEMENTS(paint_properties); ++i) {
            if (g_ascii_strcasecmp(property, paint_properties[i]) == 0) {
                inline_paints[i] = colon + 1;
                break;
            }
        }
    }

    for (size_t i = 0; i < G_N_ELEMENTS(paint_properties); ++i) {
        xmlChar *attribute = inline_paints[i] ? NULL :
            xmlGetNoNsProp(node, BAD_CAST paint_properties[i]);
        const char *value = attribute ? (const char *)attribute : inline_paints[i];
        bool wide = value && scan_paint(scan, value);
        xmlFree(attribute);
        if (wide) {
            return true;
        }
    }
    return false;
}

static bool scan_element(struct GamutScan *scan, xmlNodePtr node, bool referenced)
{
    if (node->type != XML_ELEMENT_NODE ||
        (node->ns && !xmlStrEqual(node->ns->href, BAD_CAST "http://www.w3.org/2000/svg"))) {
        return false;
    }

    bool gradient = xmlStrEqual(node->name, BAD_CAST "linearGradient") ||
        xmlStrEqual(node->name, BAD_CAST "radialGradient");
    bool pattern = xmlStrEqual(node->name, BAD_CAST "pattern");
    if (xmlStrEqual(node->name, BAD_CAST "defs") || xmlStrEqual(node->name, BAD_CAST "metadata") ||
        xmlStrEqual(node->name, BAD_CAST "title") || xmlStrEqual(node->name, BAD_CAST "desc") ||
        xmlStrEqual(node->name, BAD_CAST "style") ||
        (!referenced && (gradient || pattern || xmlStrEqual(node->name, BAD_CAST "symbol")))) {
        return false;
    }
    if (scan_paints(scan, node)) {
        return true;
    }
    if (gradient || pattern || xmlStrEqual(node->name, BAD_CAST "use")) {
        xmlChar *href = xmlGetNoNsProp(node, BAD_CAST "href");
        if (!href) {
            href = xmlGetNsProp(node, BAD_CAST "href", BAD_CAST "http://www.w3.org/1999/xlink");
        }
        if (href && href[0] == '#') {
            queue_reference(scan, (const char *)href + 1);
        }
        xmlFree(href);
    }
    for (xmlNodePtr child = node->children; child; child = child->next) {
        if (scan_element(scan, child, false)) {
            return true;
        }
    }
    return false;
}

/* CoreSVG reports the source gamut even when the specified Display P3 color
 * fits in sRGB. This covers presentation and inline paints and their local
 * references. Stylesheet rules and embedded raster profiles need their own
 * handling. The Cairo output remains sRGB. */
static bool contains_wide_gamut(xmlNodePtr root)
{
    static GRegex *p3;
    static GRegex *url;
    static gsize initialized;
    if (g_once_init_enter(&initialized)) {
        p3 = g_regex_new("^\\s*color\\(\\s*display-p3\\s+" CSS_NUMBER "\\s+"
            CSS_NUMBER "\\s+" CSS_NUMBER "(?:\\s*/\\s*" CSS_NUMBER ")?\\s*\\)"
            "\\s*(?:!\\s*important\\s*)?\\z", G_REGEX_CASELESS, 0, NULL);
        url = g_regex_new("^\\s*url\\(\\s*(['\"]?)#([^\\s'\")]+)\\1\\s*\\)",
            G_REGEX_CASELESS, 0, NULL);
        g_once_init_leave(&initialized, 1);
    }
    struct GamutScan scan = {
        .ids = g_hash_table_new_full(g_str_hash, g_str_equal, (GDestroyNotify)xmlFree, NULL),
        .references = g_hash_table_new(g_direct_hash, g_direct_equal),
        .pending = G_QUEUE_INIT,
        .p3 = p3,
        .url = url
    };
    index_ids(&scan, root);
    bool wide = scan_element(&scan, root, false);
    while (!wide && !g_queue_is_empty(&scan.pending)) {
        wide = scan_element(&scan, g_queue_pop_head(&scan.pending), true);
    }
    g_queue_clear(&scan.pending);
    g_hash_table_destroy(scan.references);
    g_hash_table_destroy(scan.ids);
    return wide;
}

/*
 * The time that librsvg needs for characters without an element between them
 * grows with the square of their number, so a longer text could block the
 * program. The limit is a choice of Darling, macOS draws much longer texts.
 * 2048 bytes take up to about 0.3 s, and some seconds with a few characters
 * that have very many edges.
 */
enum { MAX_TEXT_RUN = 2048 };

static bool has_long_text(xmlNodePtr node, bool in_text, size_t *run)
{
    for (; node; node = node->next) {
        if (node->type == XML_TEXT_NODE || node->type == XML_CDATA_SECTION_NODE) {
            *run += xmlStrlen(node->content);
            if (in_text && *run > MAX_TEXT_RUN) {
                return true;
            }
        } else if (node->type == XML_ENTITY_REF_NODE) {
            xmlEntityPtr entity = xmlGetDocEntity(node->doc, node->name);
            if (entity && has_long_text(entity->children, in_text, run)) {
                return true;
            }
        } else if (node->type == XML_ELEMENT_NODE) {
            *run = 0;
            if (has_long_text(node->children, in_text || xmlStrEqual(node->name, BAD_CAST "text"), run)) {
                return true;
            }
            *run = 0;
        }
    }
    return false;
}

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

/*
 * QUIRK: A root dimension that is missing or not positive is that of the
 * viewBox. Without a viewBox it is that of the bounds of the shapes with
 * their strokes, and bounds that start right of or below the origin are drawn
 * at the origin. macOS 26.7.3 reference, tests/src/core-svg-document.c.
 */
static void complete_dimensions(DarlingSVGRenderer *renderer, xmlDocPtr xml, const RsvgRectangle *box)
{
    DarlingSVGDimensions *size = &renderer->dimensions;
    if (size->width > 0 && size->height > 0) {
        return;
    }
    size->width = size->width > 0 ? size->width : box->width;
    size->height = size->height > 0 ? size->height : box->height;

    /* librsvg draws nothing with a zero, and with one dimension it does not keep the scale. */
    xmlNodePtr root = xmlDocGetRootElement(xml);
    xmlUnsetProp(root, BAD_CAST "width");
    xmlUnsetProp(root, BAD_CAST "height");
    xmlChar *text = NULL;
    int length = 0;
    xmlDocDumpMemory(xml, &text, &length);
    RsvgHandle *handle = text ? rsvg_handle_new_from_data(text, length, NULL) : NULL;
    xmlFree(text);
    if (!handle) {
        return;
    }
    rsvg_handle_set_dpi(handle, 72.0);
    g_object_unref(renderer->handle);
    renderer->handle = handle;

    const RsvgRectangle viewport = { .width = 100, .height = 100 };
    RsvgRectangle ink;
    if ((size->width > 0 && size->height > 0) ||
        !rsvg_handle_get_geometry_for_layer(handle, NULL, &viewport, &ink, NULL, NULL)) {
        return;
    }
    size->width = size->width > 0 ? size->width : ink.width;
    size->height = size->height > 0 ? size->height : ink.height;
    renderer->origin_x = fmax(ink.x, 0);
    renderer->origin_y = fmax(ink.y, 0);
}

DarlingSVGRenderer *darling_svg_create(const uint8_t *bytes, uint32_t length)
{
    if (!bytes || length == 0 || length > INT_MAX) {
        return NULL;
    }
    xmlDocPtr xml = xmlReadMemory((const char *)bytes, (int)length, NULL, NULL,
        XML_PARSE_NONET | XML_PARSE_NOERROR | XML_PARSE_NOWARNING);
    xmlNodePtr root = xml ? xmlDocGetRootElement(xml) : NULL;
    size_t run = 0;
    if (!root || !xmlStrEqual(root->name, BAD_CAST "svg") || has_long_text(root, false, &run)) {
        xmlFreeDoc(xml);
        return NULL;
    }

    RsvgHandle *handle = rsvg_handle_new_from_data(bytes, length, NULL);
    if (!handle) {
        xmlFreeDoc(xml);
        return NULL;
    }
    DarlingSVGRenderer *renderer = calloc(1, sizeof(*renderer));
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
    renderer->contains_wide_gamut = contains_wide_gamut(root);
    complete_dimensions(renderer, xml, &box);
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

int darling_svg_contains_wide_gamut(DarlingSVGRenderer *renderer)
{
    return renderer->contains_wide_gamut;
}

int darling_svg_layer_bounds(DarlingSVGRenderer *renderer, const char *fragment,
    DarlingSVGRectangle *bounds)
{
    const DarlingSVGDimensions size = renderer->dimensions;
    if (!(size.width > 0 && size.height > 0)) {
        return 0;
    }

    RsvgRectangle viewport = { .width = size.width, .height = size.height };
    RsvgRectangle logical;
    if (!rsvg_handle_get_geometry_for_layer(renderer->handle, fragment, &viewport, NULL, &logical, NULL)) {
        return 0;
    }
    *bounds = (DarlingSVGRectangle) {
        logical.x - renderer->origin_x, logical.y - renderer->origin_y, logical.width, logical.height
    };
    return 1;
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
    cairo_translate(cr, -renderer->origin_x, -renderer->origin_y);
    RsvgRectangle viewport = {
        .width = canvas_width + renderer->origin_x, .height = canvas_height + renderer->origin_y
    };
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
