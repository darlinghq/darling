/* Copyright (C) 2026 Lubos Dolezel */
#pragma once

#include <stdint.h>

typedef struct DarlingHEIFSource DarlingHEIFSource;

enum {
    DARLING_HEIF_HEIC = 1,
    DARLING_HEIF_AVIF = 2,
};

typedef struct {
    uint32_t type;
    uint32_t count;
    uint32_t primary_index;
} DarlingHEIFSourceInfo;

typedef struct {
    uint32_t width;
    uint32_t height;
    uint32_t orientation;
    uint32_t depth;
    uint32_t alpha;
    uint32_t premultiplied;
    uint32_t profile_length;
    uint32_t display_p3;
} DarlingHEIFImageInfo;

uint32_t darling_heif_supported(uint32_t type);
DarlingHEIFSource *darling_heif_open(const void *data, uint32_t length, DarlingHEIFSourceInfo *info);
void darling_heif_close(DarlingHEIFSource *source);
uint32_t darling_heif_image_info(DarlingHEIFSource *source, uint32_t index, DarlingHEIFImageInfo *info);
uint32_t darling_heif_copy_profile(DarlingHEIFSource *source, uint32_t index, void *profile, uint32_t length);
/* RGBA bytes, with big-endian samples for images deeper than 8 bits. */
uint32_t darling_heif_decode(DarlingHEIFSource *source, uint32_t index, void *rgba, uint32_t length);
