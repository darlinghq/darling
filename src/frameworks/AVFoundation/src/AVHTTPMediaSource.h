/*
 This file is part of Darling.
 Copyright (C) 2026 Darling Developers - GPLv3+ (see LICENSE).
*/

#ifndef AVHTTPMediaSource_h
#define AVHTTPMediaSource_h

#include "AVPlaybackEngine.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct AVHTTPMediaSource AVHTTPMediaSource;

AVHTTPMediaSource *AVHTTPMediaSourceOpen(const char *url, AVPECancelToken *cancelToken);
void AVHTTPMediaSourceCancel(AVHTTPMediaSource *src);
void AVHTTPMediaSourceClose(AVHTTPMediaSource *src);
int AVHTTPMediaSourceRead(AVHTTPMediaSource *src, uint8_t *buffer, int size);
int64_t AVHTTPMediaSourceSeek(AVHTTPMediaSource *src, int64_t offset, int whence);
int64_t AVHTTPMediaSourceSize(const AVHTTPMediaSource *src);
bool AVHTTPMediaSourceIsSeekable(const AVHTTPMediaSource *src);

#ifdef __cplusplus
}
#endif

#endif
