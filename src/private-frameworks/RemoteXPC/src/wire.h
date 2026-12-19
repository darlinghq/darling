/* Copyright (C) 2026 Lubos Dolezel */
#ifndef DARLING_REMOTE_XPC_WIRE_H
#define DARLING_REMOTE_XPC_WIRE_H

#include <stddef.h>
#include <stdint.h>
#include <xpc/xpc.h>

enum {
    RXPC_FLAG_BASE = 0x00000001,
    RXPC_FLAG_PAYLOAD = 0x00000100,
    RXPC_FLAG_EXPECT_REPLY = 0x00010000,
    RXPC_FLAG_REPLY = 0x00020000,
    RXPC_FLAG_HANDSHAKE = 0x00400000,
    RXPC_HEADER_SIZE = 24,
    RXPC_MAX_PAYLOAD = 16 * 1024 * 1024,
};

enum rxpc_wire_result {
    RXPC_WIRE_COMPLETE,
    RXPC_WIRE_INCOMPLETE,
    RXPC_WIRE_INVALID,
};

struct rxpc_message {
    uint32_t flags;
    uint64_t identifier;
    xpc_object_t payload;
};

/* The encoded bytes belong to the caller. A decoded payload is retained. */
int rxpc_wire_encode(const struct rxpc_message *message, uint8_t **bytes, size_t *length);
enum rxpc_wire_result rxpc_wire_decode(const uint8_t *bytes, size_t length,
    struct rxpc_message *message, size_t *consumed);

#endif
