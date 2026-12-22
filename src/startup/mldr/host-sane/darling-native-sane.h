/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#pragma once

#include <stdint.h>

/*
 * A flat view of the SANE API (https://sane-project.gitlab.io/standard/) for callers on the other side of the
 * host/guest boundary: only 32-bit integers, strings and byte buffers cross it, so it has one layout for every
 * guest architecture. Functions that return int32_t return a SANE_Status unless said otherwise; devices are
 * named by small integers instead of SANE_Handle pointers.
 */

enum {
    DARLING_SANE_GOOD = 0,
    DARLING_SANE_UNSUPPORTED = 1,
    DARLING_SANE_CANCELLED = 2,
    DARLING_SANE_DEVICE_BUSY = 3,
    DARLING_SANE_INVAL = 4,
    DARLING_SANE_EOF = 5,
    DARLING_SANE_JAMMED = 6,
    DARLING_SANE_NO_DOCS = 7,
    DARLING_SANE_COVER_OPEN = 8,
    DARLING_SANE_IO_ERROR = 9,
    DARLING_SANE_NO_MEM = 10,
    DARLING_SANE_ACCESS_DENIED = 11,
};

/* SANE_Value_Type, SANE_Unit, SANE_Constraint_Type and the capability bits. */
enum { DARLING_SANE_TYPE_BOOL, DARLING_SANE_TYPE_INT, DARLING_SANE_TYPE_FIXED, DARLING_SANE_TYPE_STRING };
enum { DARLING_SANE_UNIT_NONE, DARLING_SANE_UNIT_PIXEL, DARLING_SANE_UNIT_BIT, DARLING_SANE_UNIT_MM, DARLING_SANE_UNIT_DPI };
enum { DARLING_SANE_CONSTRAINT_NONE, DARLING_SANE_CONSTRAINT_RANGE, DARLING_SANE_CONSTRAINT_WORD_LIST, DARLING_SANE_CONSTRAINT_STRING_LIST };
#define DARLING_SANE_CAP_SOFT_SELECT 1
#define DARLING_SANE_CAP_INACTIVE 32

/* SANE_Frame */
enum { DARLING_SANE_FRAME_GRAY, DARLING_SANE_FRAME_RGB, DARLING_SANE_FRAME_RED, DARLING_SANE_FRAME_GREEN, DARLING_SANE_FRAME_BLUE };

#define DARLING_SANE_MAX_WORDS 64

typedef struct {
    int32_t index;
    int32_t type;
    int32_t unit;
    int32_t size;
    int32_t cap;
    int32_t constraint;
    int32_t min, max, quant;                    /* of a range constraint */
    int32_t word_count;                         /* of a word list constraint */
    int32_t words[DARLING_SANE_MAX_WORDS];
} DarlingSANEOption;

typedef struct {
    int32_t format;
    int32_t last_frame;
    int32_t bytes_per_line;
    int32_t pixels_per_line;
    int32_t lines;                              /* -1 when unknown */
    int32_t depth;
} DarlingSANEParameters;

/* Returns non-zero when the host's libsane can be loaded. */
int32_t darling_sane_available(void);
int32_t darling_sane_init(void);
void darling_sane_exit(void);
int32_t darling_sane_get_devices(int32_t *count);
/* Name, vendor and model of device `index` of the last darling_sane_get_devices(), each cut to `size` bytes. */
int32_t darling_sane_get_device(int32_t index, char *name, char *vendor, char *model, uint32_t size);
int32_t darling_sane_open(const char *name, int32_t *handle);
void darling_sane_close(int32_t handle);
/* Looks an option up by its SANE name; DARLING_SANE_UNSUPPORTED if the device has none. */
int32_t darling_sane_find_option(int32_t handle, const char *name, DarlingSANEOption *option);
/* Entry `item` of a string list constraint; DARLING_SANE_EOF past the last one. */
int32_t darling_sane_option_string(int32_t handle, int32_t option, int32_t item, char *value, uint32_t size);
int32_t darling_sane_get_value(int32_t handle, int32_t option, int32_t *value);
int32_t darling_sane_set_value(int32_t handle, int32_t option, int32_t value, int32_t *info);
int32_t darling_sane_get_string(int32_t handle, int32_t option, char *value, uint32_t size);
int32_t darling_sane_set_string(int32_t handle, int32_t option, const char *value, int32_t *info);
int32_t darling_sane_start(int32_t handle);
int32_t darling_sane_get_parameters(int32_t handle, DarlingSANEParameters *parameters);
int32_t darling_sane_read(int32_t handle, uint8_t *data, int32_t max_length, int32_t *length);
void darling_sane_cancel(int32_t handle);
void darling_sane_strstatus(int32_t status, char *text, uint32_t size);
