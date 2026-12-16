/* SPDX-License-Identifier: GPL-3.0-only */

#pragma once

#include <CoreGraphics/CoreGraphics.h>
#include <darling-native-svg.h>
#include <stdbool.h>

DarlingSVGRenderer *svg_renderer_create(const void *bytes, uint32_t length);
void svg_renderer_destroy(DarlingSVGRenderer *renderer);
void svg_renderer_dimensions(DarlingSVGRenderer *renderer, DarlingSVGDimensions *dimensions);
bool svg_renderer_contains_wide_gamut(DarlingSVGRenderer *renderer);
CGRect svg_renderer_layer_bounds(DarlingSVGRenderer *renderer, const char *fragment);
CGImageRef svg_renderer_image(DarlingSVGRenderer *renderer, CGSize canvas, uint32_t width, uint32_t height);
