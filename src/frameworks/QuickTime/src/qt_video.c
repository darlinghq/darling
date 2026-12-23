/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

/* Video decoding, written from the public descriptions of the two formats:
 * T. Ferguson, "Cinepak (CVID) stream format", and the MultimediaWiki page
 * "Apple QuickTime RLE". Image descriptions and color tables: Inside
 * Macintosh: QuickTime, "Image Descriptions", and Imaging With QuickDraw,
 * "Color Tables". */

#include "qt_video.h"

#include <stdlib.h>
#include <string.h>

#define QT_VIDEO_MAX_SIDE 2048
#define CVID_MAX_STRIPS 32

struct cvid_entry {
    uint8_t rgb[4][3]; /* the four pixels of a 2 x 2 block */
};

struct cvid_strip {
    struct cvid_entry v4[256];
    struct cvid_entry v1[256];
};

struct qt_video {
    uint32_t codec;
    int width, height;
    struct qt_mov_sample *samples;  /* offsets into data */
    size_t count;
    uint8_t *data;
    uint8_t *argb;
    size_t decoded;                 /* samples decoded so far */
    struct cvid_strip *strips;      /* Cinepak */
    uint8_t palette[256][3];        /* Animation */
};

static uint32_t be16(const uint8_t *p)
{
    return (uint32_t)p[0] << 8 | p[1];
}

static uint32_t be32(const uint8_t *p)
{
    return be16(p) << 16 | be16(p + 2);
}

static uint8_t clamp(int v)
{
    return v < 0 ? 0 : v > 255 ? 255 : (uint8_t)v;
}

static void put_pixel(struct qt_video *v, int x, int y, const uint8_t rgb[3])
{
    if (x < 0 || y < 0 || x >= v->width || y >= v->height)
        return;
    uint8_t *p = v->argb + ((size_t)y * v->width + x) * 4;
    p[0] = 0xFF;
    p[1] = rgb[0];
    p[2] = rgb[1];
    p[3] = rgb[2];
}

/* Cinepak. */

/* A codebook chunk. Bit 0x0100 of the id: only the entries whose flag bit is
 * set follow; bit 0x0400: luminance only, without chrominance. */
static void cvid_codebook(struct cvid_entry *book, unsigned id,
                          const uint8_t *p, const uint8_t *end)
{
    const size_t size = id & 0x0400 ? 4 : 6;
    uint32_t flags = 0;
    int bits = 0;

    for (int i = 0; i < 256; i++) {
        if (id & 0x0100) {
            if (!bits) {
                if (end - p < 4)
                    return;
                flags = be32(p);
                p += 4;
                bits = 32;
            }
            const int present = flags >> 31;
            flags <<= 1;
            bits--;
            if (!present)
                continue;
        }
        if ((size_t)(end - p) < size)
            return;
        const int u = size == 6 ? (int8_t)p[4] : 0;
        const int w = size == 6 ? (int8_t)p[5] : 0;
        for (int k = 0; k < 4; k++) {
            const int y = p[k];
            book[i].rgb[k][0] = clamp(y + 2 * w);
            book[i].rgb[k][1] = clamp(y - u / 2 - w);
            book[i].rgb[k][2] = clamp(y + 2 * u);
        }
        p += size;
    }
}

/* One entry covering a 4 x 4 block: each of its pixels fills 2 x 2. */
static void cvid_block_v1(struct qt_video *v, int x, int y,
                          const struct cvid_entry *e)
{
    for (int dy = 0; dy < 4; dy++)
        for (int dx = 0; dx < 4; dx++)
            put_pixel(v, x + dx, y + dy, e->rgb[(dy / 2) * 2 + dx / 2]);
}

/* Four entries, one for each 2 x 2 quarter of the block. */
static void cvid_block_v4(struct qt_video *v, int x, int y,
                          const struct cvid_strip *s, const uint8_t *index)
{
    for (int dy = 0; dy < 4; dy++)
        for (int dx = 0; dx < 4; dx++) {
            const struct cvid_entry *e = &s->v4[index[(dy / 2) * 2 + dx / 2]];
            put_pixel(v, x + dx, y + dy, e->rgb[(dy % 2) * 2 + dx % 2]);
        }
}

/* The next bit of the flag words mixed into a vector chunk. */
struct cvid_bits {
    uint32_t flags;
    int left;
};

static int cvid_bit(struct cvid_bits *b, const uint8_t **p, const uint8_t *end)
{
    if (!b->left) {
        if (end - *p < 4)
            return -1;
        b->flags = be32(*p);
        *p += 4;
        b->left = 32;
    }
    const int bit = b->flags >> 31;
    b->flags <<= 1;
    b->left--;
    return bit;
}

/* The image of a strip. Chunk 0x3000: a flag bit per block chooses V4 or V1;
 * 0x3100: a first bit says whether the block changes at all; 0x3200: every
 * block is V1. */
static void cvid_vectors(struct qt_video *v, const struct cvid_strip *s,
                         unsigned id, const uint8_t *p, const uint8_t *end,
                         int top, int left, int bottom, int right)
{
    struct cvid_bits bits = { 0, 0 };

    for (int y = top; y < bottom; y += 4)
        for (int x = left; x < right; x += 4) {
            int four = 0;
            if (id & 0x0100) {
                const int coded = cvid_bit(&bits, &p, end);
                if (coded < 0)
                    return;
                if (!coded)
                    continue;
            }
            if (!(id & 0x0200)) {
                four = cvid_bit(&bits, &p, end);
                if (four < 0)
                    return;
            }
            if (four) {
                if (end - p < 4)
                    return;
                cvid_block_v4(v, x, y, s, p);
                p += 4;
            } else {
                if (end - p < 1)
                    return;
                cvid_block_v1(v, x, y, &s->v1[*p++]);
            }
        }
}

/* A frame: a 10-byte header, then strips, each a 12-byte header and chunks.
 * Each strip number keeps its codebooks from frame to frame; unless bit 0 of
 * the frame flags is set, a strip after the first starts with those of the
 * strip before it. */
static void cvid_decode(struct qt_video *v, const uint8_t *data, size_t length)
{
    if (length < 10)
        return;
    const uint8_t flags = data[0];
    unsigned strips = be16(data + 8);
    const uint8_t *p = data + 10, *end = data + length;
    int above = 0;

    if (strips > CVID_MAX_STRIPS)
        strips = CVID_MAX_STRIPS;
    for (unsigned i = 0; i < strips && end - p >= 12; i++) {
        struct cvid_strip *s = &v->strips[i];
        size_t size = be16(p + 2);
        int top = be16(p + 4), left = be16(p + 6);
        int bottom = be16(p + 8), right = be16(p + 10);

        if (size < 12)
            return;
        if (size > (size_t)(end - p))
            size = end - p;
        /* A strip that starts at 0 follows the one above, and its bottom is
         * its height. */
        if (top == 0) {
            top = above;
            bottom += above;
        }
        above = bottom;
        if (i > 0 && !(flags & 1))
            *s = v->strips[i - 1];

        const uint8_t *c = p + 12, *stop = p + size;
        while (stop - c >= 4) {
            const unsigned id = be16(c);
            size_t n = be16(c + 2);
            if (n < 4)
                break;
            if (n > (size_t)(stop - c))
                n = stop - c;
            if ((id & 0xF000) == 0x2000)
                cvid_codebook(id & 0x0200 ? s->v1 : s->v4, id, c + 4, c + n);
            else if ((id & 0xF000) == 0x3000)
                cvid_vectors(v, s, id, c + 4, c + n, top, left, bottom,
                             right);
            c += n;
        }
        p += size;
    }
}

/* Animation, 8 bits. A chunk: its size, a header word, optionally the range
 * of lines it changes, then for each line a skip byte and run codes. Skips
 * and runs count groups of four pixels. */
static void rle_group(struct qt_video *v, int *x, int y, const uint8_t *g)
{
    for (int i = 0; i < 4; i++)
        put_pixel(v, (*x)++, y, v->palette[g[i]]);
}

static void rle_decode(struct qt_video *v, const uint8_t *data, size_t length)
{
    if (length < 6)
        return;
    const uint8_t *p = data + 6, *end = data + length;
    int line = 0, lines = v->height;

    if (be16(data + 4) & 0x0008) {
        if (end - p < 8)
            return;
        line = be16(p);
        lines = be16(p + 4);
        p += 8;
    }
    for (; lines > 0 && line < v->height; lines--, line++) {
        if (p >= end || !*p)
            return;
        int x = (*p++ - 1) * 4;
        for (;;) {
            if (p >= end)
                return;
            const int code = (int8_t)*p++;
            if (code == -1)
                break;
            if (code == 0) {
                if (p >= end || !*p)
                    return;
                x += (*p++ - 1) * 4;
            } else if (code > 0) {
                for (int i = 0; i < code; i++, p += 4) {
                    if (end - p < 4)
                        return;
                    rle_group(v, &x, line, p);
                }
            } else {
                if (end - p < 4)
                    return;
                for (int i = 0; i < -code; i++)
                    rle_group(v, &x, line, p);
                p += 4;
            }
        }
    }
}

/* The color table of an indexed movie: in the description after its 86 fixed
 * bytes when the table id is 0, otherwise the standard one of the depth, of
 * which only the 8-bit system table is made here: a 6 x 6 x 6 cube from
 * white, without black, then ramps of red, green, blue and gray, then
 * black. */
static void system_palette(uint8_t palette[256][3])
{
    static const uint8_t ramp[10] = { 0xEE, 0xDD, 0xBB, 0xAA, 0x88,
                                      0x77, 0x55, 0x44, 0x22, 0x11 };
    int n = 0;

    for (int r = 5; r >= 0; r--)
        for (int g = 5; g >= 0; g--)
            for (int b = 5; b >= 0; b--) {
                if (!r && !g && !b)
                    continue;
                palette[n][0] = r * 0x33;
                palette[n][1] = g * 0x33;
                palette[n++][2] = b * 0x33;
            }
    for (int channel = 0; channel < 4; channel++)
        for (int i = 0; i < 10; i++, n++)
            for (int k = 0; k < 3; k++)
                palette[n][k] = channel == 3 || channel == k ? ramp[i] : 0;
    memset(palette[255], 0, 3);
}

static int read_palette(struct qt_video *v, const uint8_t *desc, size_t length)
{
    const int table = (int16_t)be16(desc + 84);

    if (table != 0) {
        system_palette(v->palette);
        return 1;
    }
    if (length < 86 + 8)
        return 0;
    const uint8_t *t = desc + 86;
    const unsigned flags = be16(t + 4);
    const unsigned entries = be16(t + 6) + 1;
    if (entries > 256 || length - 94 < entries * 8)
        return 0;
    for (unsigned i = 0; i < entries; i++) {
        const uint8_t *e = t + 8 + i * 8;
        /* In a device color table the position is the index. */
        const unsigned index = flags & 0x8000 ? i : be16(e) & 0xFF;
        v->palette[index][0] = e[2];
        v->palette[index][1] = e[4];
        v->palette[index][2] = e[6];
    }
    return 1;
}

struct qt_video *qt_video_new(const struct qt_mov_samples *samples,
                              const void *data, size_t data_length)
{
    const uint8_t *d = samples->description;

    if (!data || !samples->count || samples->description_length < 86)
        return NULL;
    const uint32_t codec = be32(d + 4);
    const int width = be16(d + 32), height = be16(d + 34);
    const int depth = be16(d + 82);
    if (width <= 0 || height <= 0 || width > QT_VIDEO_MAX_SIDE ||
        height > QT_VIDEO_MAX_SIDE)
        return NULL;
    if (codec != 0x63766964 /* cvid */ &&
        !(codec == 0x726C6520 /* rle  */ && depth == 8))
        return NULL;

    size_t total = 0;
    for (size_t i = 0; i < samples->count; i++) {
        const struct qt_mov_sample *s = &samples->items[i];
        if (s->offset > data_length || s->size > data_length - s->offset ||
            s->size > SIZE_MAX / 2 - total)
            return NULL;
        total += s->size;
    }

    struct qt_video *v = calloc(1, sizeof(*v));
    if (!v)
        return NULL;
    v->codec = codec;
    v->width = width;
    v->height = height;
    v->count = samples->count;
    v->samples = calloc(v->count, sizeof(*v->samples));
    v->data = malloc(total ? total : 1);
    v->argb = calloc((size_t)width * height, 4);
    if (codec == 0x63766964)
        v->strips = calloc(CVID_MAX_STRIPS, sizeof(*v->strips));
    if (!v->samples || !v->data || !v->argb ||
        (codec == 0x63766964 && !v->strips) ||
        (codec != 0x63766964 &&
         !read_palette(v, d, samples->description_length))) {
        qt_video_free(v);
        return NULL;
    }
    size_t at = 0;
    for (size_t i = 0; i < v->count; i++) {
        v->samples[i] = samples->items[i];
        v->samples[i].offset = at;
        memcpy(v->data + at, (const uint8_t *)data + samples->items[i].offset,
               samples->items[i].size);
        at += samples->items[i].size;
    }
    return v;
}

void qt_video_free(struct qt_video *video)
{
    if (!video)
        return;
    free(video->samples);
    free(video->data);
    free(video->argb);
    free(video->strips);
    free(video);
}

void qt_video_size(const struct qt_video *video, int *width, int *height)
{
    *width = video->width;
    *height = video->height;
}

size_t qt_video_sample_at(const struct qt_video *video, uint64_t time)
{
    size_t low = 0, high = video->count;

    while (high - low > 1) {
        const size_t middle = low + (high - low) / 2;
        if (video->samples[middle].time <= time)
            low = middle;
        else
            high = middle;
    }
    return low;
}

/* A picture builds on the one before, so going back decodes from the start
 * again. */
const uint8_t *qt_video_frame(struct qt_video *video, size_t index)
{
    if (index >= video->count)
        index = video->count - 1;
    if (index + 1 < video->decoded) {
        video->decoded = 0;
        memset(video->argb, 0, (size_t)video->width * video->height * 4);
        if (video->strips)
            memset(video->strips, 0,
                   CVID_MAX_STRIPS * sizeof(*video->strips));
    }
    for (; video->decoded <= index; video->decoded++) {
        const struct qt_mov_sample *s = &video->samples[video->decoded];
        const uint8_t *p = video->data + s->offset;

        if (video->codec == 0x63766964)
            cvid_decode(video, p, s->size);
        else
            rle_decode(video, p, s->size);
    }
    return video->argb;
}
