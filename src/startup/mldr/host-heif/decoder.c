/* Copyright (C) 2026 Lubos Dolezel */
#include "darling-native-heif.h"

#include <libheif/heif.h>
#include <libheif/heif_properties.h>
#include <limits.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

struct DarlingHEIFSource {
    struct heif_context *context;
    void *bytes;
    heif_item_id *items;
    uint32_t count;
};

// Coordinates in the current view mapped back into the decoded image.
struct ImageView {
    int width, height;
    int x, y;
    int xx, xy, yx, yy;
};

struct RawRegion {
    int x, y;
    uint32_t width, height, orientation;
};

void darling_heif_close(DarlingHEIFSource *source)
{
    if (!source)
        return;
    if (source->context)
        heif_context_free(source->context);
    free(source->items);
    free(source->bytes);
    free(source);
}

static pthread_once_t heif_once = PTHREAD_ONCE_INIT;
static bool heif_ready;

static void initialize_heif(void)
{
    heif_ready = heif_init(NULL).code == heif_error_Ok;
    if (heif_ready)
        atexit(heif_deinit);
}

uint32_t darling_heif_supported(uint32_t type)
{
    pthread_once(&heif_once, initialize_heif);
    if (!heif_ready)
        return 0;
    switch (type) {
    case DARLING_HEIF_HEIC:
        return heif_have_decoder_for_format(heif_compression_HEVC);
    case DARLING_HEIF_AVIF:
        return heif_have_decoder_for_format(heif_compression_AV1);
    default:
        return 0;
    }
}

static uint32_t image_type(const void *data, uint32_t length)
{
    if (length < 12)
        return 0;
    int bytes = length > INT_MAX ? INT_MAX : (int)length;
    const char *mime = heif_get_file_mime_type(data, bytes);
    if (strcmp(mime, "image/heic") == 0)
        return DARLING_HEIF_HEIC;
    if (strcmp(mime, "image/avif") == 0)
        return DARLING_HEIF_AVIF;
    // The major brand can be generic even when the file declares a still codec.
    if (strcmp(mime, "image/heif") == 0) {
        if (heif_has_compatible_brand(data, bytes, "avif") == 1)
            return DARLING_HEIF_AVIF;
        static const char * const hevc_brands[] = { "heic", "heix", "heis", "heim" };
        for (size_t i = 0; i < sizeof hevc_brands / sizeof hevc_brands[0]; ++i) {
            if (heif_has_compatible_brand(data, bytes, hevc_brands[i]) == 1)
                return DARLING_HEIF_HEIC;
        }
    }
    return 0;
}

DarlingHEIFSource *darling_heif_open(const void *data, uint32_t length, DarlingHEIFSourceInfo *info)
{
    uint32_t type = image_type(data, length);
    if (!darling_heif_supported(type))
        return NULL;

    DarlingHEIFSource *source = calloc(1, sizeof(*source));
    if (!source)
        return NULL;
    source->context = heif_context_alloc();
    source->bytes = malloc(length);
    if (!source->context || !source->bytes)
        goto failure;

    memcpy(source->bytes, data, length);
    if (heif_context_read_from_memory_without_copy(source->context, source->bytes, length, NULL).code != heif_error_Ok)
        goto failure;

    int count = heif_context_get_number_of_top_level_images(source->context);
    heif_item_id primary;
    if (count < 1 || heif_context_get_primary_image_ID(source->context, &primary).code != heif_error_Ok)
        goto failure;

    source->items = calloc(count, sizeof(*source->items));
    if (!source->items)
        goto failure;
    if (heif_context_get_list_of_top_level_image_IDs(source->context, source->items, count) != count)
        goto failure;

    for (int i = 0; i < count; ++i) {
        if (source->items[i] == primary) {
            source->count = count;
            *info = (DarlingHEIFSourceInfo){ type, count, i };
            return source;
        }
    }

failure:
    darling_heif_close(source);
    return NULL;
}

static void move_origin(struct ImageView *view, int x, int y)
{
    view->x += x * view->xx + y * view->yx;
    view->y += x * view->xy + y * view->yy;
}

static bool apply_transform(struct heif_context *context, heif_item_id item,
                            heif_property_id property, struct ImageView *view)
{
    switch (heif_item_get_property_type(context, item, property)) {
    case heif_item_property_type_transform_rotation: {
        int angle = heif_item_get_property_transform_rotation_ccw(context, item, property);
        if (angle < 0)
            return false;
        for (int degrees = 0; degrees < angle; degrees += 90) {
            move_origin(view, view->width - 1, 0);
            *view = (struct ImageView){ view->height, view->width, view->x, view->y,
                view->yx, view->yy, -view->xx, -view->xy };
        }
        break;
    }
    case heif_item_property_type_transform_mirror:
        switch (heif_item_get_property_transform_mirror(context, item, property)) {
        case heif_transform_mirror_direction_horizontal:
            move_origin(view, view->width - 1, 0);
            view->xx = -view->xx;
            view->xy = -view->xy;
            break;
        case heif_transform_mirror_direction_vertical:
            move_origin(view, 0, view->height - 1);
            view->yx = -view->yx;
            view->yy = -view->yy;
            break;
        default:
            return false;
        }
        break;
    case heif_item_property_type_transform_crop: {
        int left, top, right, bottom;
        heif_item_get_property_transform_crop_borders(context, item, property,
            view->width, view->height, &left, &top, &right, &bottom);
        if (left < 0 || top < 0 || right < 0 || bottom < 0 ||
            left >= view->width || right >= view->width - left ||
            top >= view->height || bottom >= view->height - top)
            return false;
        move_origin(view, left, top);
        view->width -= left + right;
        view->height -= top + bottom;
        break;
    }
    default:
        return false;
    }
    return true;
}

static bool raw_region(struct heif_context *context, heif_item_id item,
                       const struct heif_image_handle *handle, struct RawRegion *region)
{
    int width = heif_image_handle_get_ispe_width(handle);
    int height = heif_image_handle_get_ispe_height(handle);
    if (width <= 0 || height <= 0)
        return false;

    struct ImageView view = { width, height, 0, 0, 1, 0, 0, 1 };
    int count = heif_item_get_transformation_properties(context, item, NULL, 0);
    if (count < 0)
        return false;
    if (count) {
        heif_property_id *properties = calloc(count, sizeof(*properties));
        if (!properties)
            return false;
        bool valid = heif_item_get_transformation_properties(context, item, properties, count) == count;
        for (int i = 0; valid && i < count; ++i)
            valid = apply_transform(context, item, properties[i], &view);
        free(properties);
        if (!valid)
            return false;
    }

    // ImageIO reports the EXIF orientation and exposes the unrotated pixels.
    static const int bases[][4] = {
        { 1,  0,  0,  1}, {-1,  0,  0,  1}, {-1,  0,  0, -1}, { 1,  0,  0, -1},
        { 0,  1,  1,  0}, { 0, -1,  1,  0}, { 0, -1, -1,  0}, { 0,  1, -1,  0},
    };
    for (unsigned i = 0; i < sizeof bases / sizeof bases[0]; ++i) {
        if (view.xx == bases[i][0] && view.xy == bases[i][1] &&
            view.yx == bases[i][2] && view.yy == bases[i][3]) {
            region->orientation = i + 1;
            region->width = view.xx ? view.width : view.height;
            region->height = view.yy ? view.height : view.width;
            move_origin(&view, view.xx < 0 || view.xy < 0 ? view.width - 1 : 0,
                               view.yx < 0 || view.yy < 0 ? view.height - 1 : 0);
            region->x = view.x;
            region->y = view.y;
            return true;
        }
    }
    return false;
}

static struct heif_image_handle *image_handle(DarlingHEIFSource *source, uint32_t index)
{
    struct heif_image_handle *handle = NULL;
    if (index >= source->count ||
        heif_context_get_image_handle(source->context, source->items[index], &handle).code != heif_error_Ok)
        return NULL;
    return handle;
}

uint32_t darling_heif_image_info(DarlingHEIFSource *source, uint32_t index, DarlingHEIFImageInfo *info)
{
    struct heif_image_handle *handle = image_handle(source, index);
    if (!handle)
        return 0;

    struct RawRegion region;
    bool valid = raw_region(source->context, source->items[index], handle, &region);
    int depth = heif_image_handle_get_luma_bits_per_pixel(handle);
    size_t profile_length = heif_image_handle_get_raw_color_profile_size(handle);
    if (valid && depth > 0 && depth <= 16 && profile_length <= UINT32_MAX) {
        struct heif_color_profile_nclx *nclx = NULL;
        bool display_p3 = false;
        if (!profile_length &&
            heif_image_handle_get_nclx_color_profile(handle, &nclx).code == heif_error_Ok && nclx) {
            display_p3 = nclx->color_primaries == heif_color_primaries_SMPTE_EG_432_1 &&
                nclx->transfer_characteristics == heif_transfer_characteristic_IEC_61966_2_1;
            heif_nclx_color_profile_free(nclx);
        }
        *info = (DarlingHEIFImageInfo){ region.width, region.height, region.orientation, depth,
            heif_image_handle_has_alpha_channel(handle), heif_image_handle_is_premultiplied_alpha(handle),
            profile_length, display_p3 };
    } else {
        valid = false;
    }
    heif_image_handle_release(handle);
    return valid;
}

uint32_t darling_heif_copy_profile(DarlingHEIFSource *source, uint32_t index, void *profile, uint32_t length)
{
    struct heif_image_handle *handle = image_handle(source, index);
    if (!handle)
        return 0;
    bool ok = length != 0 && heif_image_handle_get_raw_color_profile_size(handle) == length &&
        heif_image_handle_get_raw_color_profile(handle, profile).code == heif_error_Ok;
    heif_image_handle_release(handle);
    return ok;
}

static bool copy_rows(struct heif_image *image, const struct RawRegion *region,
                      uint8_t *rgba, uint32_t length, bool wide)
{
    int stride = 0;
    const uint8_t *plane = heif_image_get_plane_readonly(image, heif_channel_interleaved, &stride);
    int width = heif_image_get_width(image, heif_channel_interleaved);
    int height = heif_image_get_height(image, heif_channel_interleaved);
    if (!plane || stride <= 0 || width <= 0 || height <= 0 ||
        region->x < 0 || region->y < 0 || region->x >= width || region->y >= height ||
        region->width > (uint32_t)(width - region->x) || region->height > (uint32_t)(height - region->y))
        return false;
    unsigned pixel = wide ? 8 : 4;
    uint64_t row = (uint64_t)region->width * pixel;
    if (row > length || region->height > length / row || (uint64_t)width * pixel > (unsigned)stride)
        return false;

    int depth = heif_image_get_bits_per_pixel_range(image, heif_channel_interleaved);
    if (wide && (depth <= 8 || depth > 16))
        return false;
    uint32_t limit = wide ? (1u << depth) - 1 : 255;
    for (uint32_t y = 0; y < region->height; ++y) {
        const uint8_t *input = plane + (size_t)(region->y + y) * stride + (size_t)region->x * pixel;
        if (wide && depth != 16) {
            for (size_t x = 0; x < row; x += 2) {
                uint32_t value = ((uint32_t)input[x] << 8) | input[x + 1];
                value = ((value & limit) * 65535 + limit / 2) / limit;
                rgba[x] = value >> 8;
                rgba[x + 1] = value & 255;
            }
        } else {
            memcpy(rgba, input, row);
        }
        rgba += row;
    }
    return true;
}

uint32_t darling_heif_decode(DarlingHEIFSource *source, uint32_t index, void *rgba, uint32_t length)
{
    struct heif_image_handle *handle = image_handle(source, index);
    if (!handle)
        return 0;
    bool ok = false;
    struct RawRegion region;
    struct heif_decoding_options *options = heif_decoding_options_alloc();
    struct heif_image *image = NULL;
    if (options && raw_region(source->context, source->items[index], handle, &region)) {
        bool wide = heif_image_handle_get_luma_bits_per_pixel(handle) > 8;
        options->ignore_transformations = 1;
        options->strict_decoding = 1;
        enum heif_chroma chroma = wide ? heif_chroma_interleaved_RRGGBBAA_BE : heif_chroma_interleaved_RGBA;
        if (heif_decode_image(handle, &image, heif_colorspace_RGB, chroma, options).code == heif_error_Ok)
            ok = copy_rows(image, &region, rgba, length, wide);
    }
    if (image)
        heif_image_release(image);
    if (options)
        heif_decoding_options_free(options);
    heif_image_handle_release(handle);
    return ok;
}
