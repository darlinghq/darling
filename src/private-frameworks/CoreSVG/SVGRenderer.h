/* SPDX-License-Identifier: GPL-3.0-only */

#pragma once

#include <CoreGraphics/CoreGraphics.h>
#include <darling-native-svg.h>

DarlingSVGRenderer *svg_renderer_create(const void *bytes, uint32_t length);
void svg_renderer_destroy(DarlingSVGRenderer *renderer);
void svg_renderer_dimensions(DarlingSVGRenderer *renderer, DarlingSVGDimensions *dimensions);
CGImageRef svg_renderer_image(DarlingSVGRenderer *renderer, CGSize canvas, uint32_t width, uint32_t height);
