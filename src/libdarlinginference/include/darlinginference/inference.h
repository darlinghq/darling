/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef DARLING_INFERENCE_H
#define DARLING_INFERENCE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct DIModel DIModel;

enum DIStatus {
    DI_OK, DI_INVALID_ARGUMENT, DI_INVALID_MODEL, DI_EXECUTION_FAILED
};

/* A successful load returns an immutable model, shareable across callers.
 * The caller must wait for active inference before destroying it. */
int di_load(const char *path, DIModel **model, char *error, size_t capacity);
void di_free(DIModel *model);
void di_dimensions(const DIModel *model, unsigned *height, unsigned *width);

/* Input is HWC RGB in [0,1]. Output is an H-by-W probability mask.
 * The buffers may overlap. The worker count includes the caller (1–4). A busy pool
 * leaves the call on its own thread. */
int di_run(const DIModel *model, const float *rgb, size_t rgb_count,
           float *mask, size_t mask_count, unsigned workers, char *error, size_t capacity);

#ifdef __cplusplus
}
#endif
#endif
