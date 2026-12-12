/* SPDX-License-Identifier: GPL-3.0-only */

#pragma once

#include <stdint.h>

typedef struct DarlingSVGRenderer DarlingSVGRenderer;

typedef struct {
    double width;
    double height;
} DarlingSVGDimensions;

typedef struct {
    double x;
    double y;
    double width;
    double height;
} DarlingSVGRectangle;

DarlingSVGRenderer *darling_svg_create(const uint8_t *bytes, uint32_t length);
void darling_svg_destroy(DarlingSVGRenderer *renderer);
void darling_svg_dimensions(DarlingSVGRenderer *renderer, DarlingSVGDimensions *dimensions);
int darling_svg_contains_wide_gamut(DarlingSVGRenderer *renderer);
int darling_svg_layer_bounds(DarlingSVGRenderer *renderer, const char *fragment,
    DarlingSVGRectangle *bounds);

/* Pixels are tightly packed premultiplied RGBA, independently of host byte order. */
int darling_svg_render(DarlingSVGRenderer *renderer, double canvas_width, double canvas_height,
    uint32_t pixel_width, uint32_t pixel_height, uint8_t *pixels, uint32_t length);
