/* SPDX-License-Identifier: GPL-3.0-only */
/* On Darling these come from a wrapper library that loads the host's FFmpeg; here FFmpeg is linked directly. */
int darling_avcodec_available(void) { return 1; }
int darling_avutil_available(void) { return 1; }
int darling_swscale_available(void) { return 1; }
int darling_avcodec_available_for(const char *const *names, unsigned long count) { return 1; }
int darling_avutil_available_for(const char *const *names, unsigned long count) { return 1; }
int darling_swscale_available_for(const char *const *names, unsigned long count) { return 1; }

/* Darling's CoreVideo exports this; the host's has no such call. 0 is its answer for memory of an unknown size. */
#include <CoreVideo/CoreVideo.h>
size_t darling_cv_pixel_buffer_plane_storage(CVPixelBufferRef buffer, size_t plane, Boolean withLaterPlanes) { return 0; }
