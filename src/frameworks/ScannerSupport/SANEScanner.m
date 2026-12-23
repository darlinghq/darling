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

#import "SANEScanner.h"
#include <elfcalls.h>
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

extern struct elf_calls *_elfcalls;

static SANEHost host;
static BOOL hostLoaded;
static pthread_once_t hostOnce = PTHREAD_ONCE_INIT;

static void loadHost(void)
{
    if (!_elfcalls || !_elfcalls->dlopen || !_elfcalls->dlsym || !_elfcalls->dlclose) {
        return;
    }
    void *library = _elfcalls->dlopen("libdarling-sane.so");
    if (!library) {
        return;
    }
#define LOAD(function) \
    do { \
        host.function = _elfcalls->dlsym(library, "darling_sane_" #function); \
        if (!host.function) { \
            _elfcalls->dlclose(library); \
            return; \
        } \
    } while (0)
    LOAD(available);
    LOAD(init);
    LOAD(exit);
    LOAD(get_devices);
    LOAD(get_device);
    LOAD(open);
    LOAD(close);
    LOAD(find_option);
    LOAD(option_string);
    LOAD(get_value);
    LOAD(set_value);
    LOAD(get_string);
    LOAD(set_string);
    LOAD(start);
    LOAD(get_parameters);
    LOAD(read);
    LOAD(cancel);
#undef LOAD
    hostLoaded = host.available() != 0;
}

const SANEHost *SANEHostLibrary(void)
{
    pthread_once(&hostOnce, loadHost);
    return hostLoaded ? &host : NULL;
}

BOOL SANEFindOption(int32_t handle, const char *name, DarlingSANEOption *option)
{
    return host.find_option(handle, name, option) == DARLING_SANE_GOOD
        && !(option->cap & DARLING_SANE_CAP_INACTIVE);
}

double SANEValue(const DarlingSANEOption *option, int32_t word)
{
    return option->type == DARLING_SANE_TYPE_FIXED ? word / 65536.0 : word;
}

static int32_t word(const DarlingSANEOption *option, double value)
{
    return (int32_t)lround(option->type == DARLING_SANE_TYPE_FIXED ? value * 65536.0 : value);
}

double SANEGetValue(int32_t handle, const char *name, double fallback)
{
    DarlingSANEOption option;
    int32_t value = 0;
    if (!SANEFindOption(handle, name, &option)
        || host.get_value(handle, option.index, &value) != DARLING_SANE_GOOD) {
        return fallback;
    }
    return SANEValue(&option, value);
}

double SANESetValue(int32_t handle, const char *name, double value)
{
    DarlingSANEOption option;
    if (!SANEFindOption(handle, name, &option) || !(option.cap & DARLING_SANE_CAP_SOFT_SELECT)) {
        return SANEGetValue(handle, name, value);
    }
    int32_t wanted = word(&option, value);
    if (option.constraint == DARLING_SANE_CONSTRAINT_RANGE) {
        if (wanted < option.min) {
            wanted = option.min;
        } else if (wanted > option.max) {
            wanted = option.max;
        }
        if (option.quant > 0) {
            wanted = option.min + (wanted - option.min + option.quant / 2) / option.quant * option.quant;
        }
    } else if (option.constraint == DARLING_SANE_CONSTRAINT_WORD_LIST && option.word_count > 0) {
        int32_t closest = option.words[0];
        for (int32_t i = 1; i < option.word_count; i++) {
            if (llabs((long long)option.words[i] - wanted) < llabs((long long)closest - wanted)) {
                closest = option.words[i];
            }
        }
        wanted = closest;
    }
    int32_t info = 0;
    host.set_value(handle, option.index, wanted, &info);
    return SANEGetValue(handle, name, value);
}

NSArray *SANEStringList(int32_t handle, const char *name)
{
    NSMutableArray *list = [NSMutableArray array];
    DarlingSANEOption option;
    char text[256];
    if (SANEFindOption(handle, name, &option)) {
        for (int32_t i = 0; host.option_string(handle, option.index, i, text, sizeof(text)) == DARLING_SANE_GOOD; i++) {
            [list addObject:[NSString stringWithUTF8String:text] ?: @""];
        }
    }
    return list;
}

NSString *SANEGetString(int32_t handle, const char *name)
{
    DarlingSANEOption option;
    char text[256];
    if (!SANEFindOption(handle, name, &option)
        || host.get_string(handle, option.index, text, sizeof(text)) != DARLING_SANE_GOOD) {
        return nil;
    }
    return [NSString stringWithUTF8String:text];
}

BOOL SANESetString(int32_t handle, const char *name, NSString *value)
{
    DarlingSANEOption option;
    int32_t info = 0;
    return value && SANEFindOption(handle, name, &option)
        && host.set_string(handle, option.index, [value UTF8String], &info) == DARLING_SANE_GOOD;
}

typedef struct {
    uint8_t *bytes;
    size_t length;
    size_t capacity;
} Buffer;

// Images larger than this are refused (and keep the sizes below within 32 bits).
#define MAX_IMAGE_BYTES ((size_t)512 * 1024 * 1024)

static int32_t readFrame(int32_t handle, Buffer *buffer, size_t expected, SANEProgress progress, void *context)
{
    buffer->length = 0;
    for (;;) {
        if (buffer->capacity - buffer->length < 32768) {
            size_t capacity = buffer->capacity ? buffer->capacity * 2 : 1024 * 1024;
            uint8_t *bytes = capacity <= MAX_IMAGE_BYTES ? realloc(buffer->bytes, capacity) : NULL;
            if (!bytes) {
                return DARLING_SANE_NO_MEM;
            }
            buffer->bytes = bytes;
            buffer->capacity = capacity;
        }
        int32_t length = 0;
        int32_t status = host.read(handle, buffer->bytes + buffer->length, 32768, &length);
        if (status == DARLING_SANE_EOF) {
            return DARLING_SANE_GOOD;
        }
        if (status != DARLING_SANE_GOOD) {
            return status;
        }
        buffer->length += length;
        if (progress && !progress(context, buffer->length, expected)) {
            return DARLING_SANE_CANCELLED;
        }
    }
}

// A page comes as one gray or RGB frame, or as three frames of one color each.
int32_t SANEReadPage(int32_t handle, SANEImage *image, SANEProgress progress, void *context)
{
    memset(image, 0, sizeof(*image));
    Buffer buffer = { NULL, 0, 0 };
    int32_t status;
    DarlingSANEParameters parameters;
    BOOL started = YES;

    for (;;) {
        if (!started && (status = host.start(handle)) != DARLING_SANE_GOOD) {
            break;
        }
        started = NO;
        if ((status = host.get_parameters(handle, &parameters)) != DARLING_SANE_GOOD) {
            break;
        }
        size_t expected = parameters.lines > 0 && parameters.bytes_per_line > 0
            ? (size_t)parameters.lines * parameters.bytes_per_line : 0;
        if ((status = readFrame(handle, &buffer, expected, progress, context)) != DARLING_SANE_GOOD) {
            break;
        }
        BOOL color = parameters.format != DARLING_SANE_FRAME_GRAY;
        BOOL separate = parameters.format >= DARLING_SANE_FRAME_RED;
        int width = parameters.pixels_per_line;
        size_t stride = parameters.bytes_per_line;
        // 16 bit samples are in the host's byte order, which may not be the guest's; they are not supported.
        if (width <= 0 || stride == 0 || (parameters.depth != 8 && (parameters.depth != 1 || color))) {
            status = DARLING_SANE_UNSUPPORTED;
            break;
        }
        size_t lineBytes = parameters.depth == 1 ? (width + 7) / 8 : (size_t)width * (color && !separate ? 3 : 1);
        int height = (int)(buffer.length / stride);
        if (stride < lineBytes || height == 0) {
            status = DARLING_SANE_IO_ERROR;
            break;
        }
        if (!image->pixels) {
            image->width = width;
            image->height = height;
            image->bitsPerPixel = color ? 24 : parameters.depth;
            image->bytesPerRow = ((size_t)width * image->bitsPerPixel + 31) / 32 * 4;
            if (image->bytesPerRow > MAX_IMAGE_BYTES / height
                || !(image->pixels = calloc(height, image->bytesPerRow))) {
                status = DARLING_SANE_NO_MEM;
                break;
            }
        } else if (width != image->width || !separate) {
            status = DARLING_SANE_IO_ERROR;
            break;
        }
        for (int y = 0; y < height && y < image->height; y++) {
            const uint8_t *in = buffer.bytes + (size_t)y * stride;
            uint8_t *out = image->pixels + (size_t)y * image->bytesPerRow;
            if (separate) {
                for (int x = 0; x < width; x++) {
                    out[x * 3 + parameters.format - DARLING_SANE_FRAME_RED] = in[x];
                }
            } else if (parameters.depth == 1) {
                // SANE has 1 for black.
                for (size_t x = 0; x < lineBytes; x++) {
                    out[x] = ~in[x];
                }
            } else {
                memcpy(out, in, lineBytes);
            }
        }
        if (parameters.last_frame) {
            break;
        }
    }

    free(buffer.bytes);
    if (status != DARLING_SANE_GOOD) {
        free(image->pixels);
        image->pixels = NULL;
    }
    return status;
}

int32_t SANEReadImage(int32_t handle, SANEImage *image)
{
    int32_t status = SANEReadPage(handle, image, NULL, NULL);
    host.cancel(handle);
    return status;
}
