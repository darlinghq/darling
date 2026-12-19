/* Copyright (C) 2026 Lubos Dolezel */
#ifndef DARLING_REMOTE_XPC_STREAM_H
#define DARLING_REMOTE_XPC_STREAM_H

#include <stdbool.h>
#include "wire.h"

struct rxpc_stream;

typedef int (*rxpc_stream_write)(const void *bytes, size_t length, void *context);
typedef int (*rxpc_stream_message)(const struct rxpc_message *message, void *context);

/* Callbacks run synchronously. The owner serializes calls into a stream. */
struct rxpc_stream *rxpc_stream_create(bool listener, rxpc_stream_write write,
    rxpc_stream_message receive, void *context);
int rxpc_stream_start(struct rxpc_stream *stream);
int rxpc_stream_read(struct rxpc_stream *stream, const void *bytes, size_t length);
int rxpc_stream_send(struct rxpc_stream *stream, const struct rxpc_message *message);
void rxpc_stream_destroy(struct rxpc_stream *stream);

#endif
