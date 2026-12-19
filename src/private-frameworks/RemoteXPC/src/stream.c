/* Copyright (C) 2026 Lubos Dolezel */
#include "stream.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

enum {
    FRAME_HEADER_SIZE = 9,
    FRAME_DATA = 0,
    FRAME_HEADERS = 1,
    FRAME_RESET = 3,
    FRAME_SETTINGS = 4,
    FRAME_PING = 6,
    FRAME_GOAWAY = 7,
    FRAME_WINDOW_UPDATE = 8,

    FRAME_ACK = 1,
    FRAME_END_HEADERS = 4,

    SETTING_MAX_STREAMS = 3,
    SETTING_INITIAL_WINDOW = 4,
    DEFAULT_WINDOW = 65535,
    RECEIVE_WINDOW = 1024 * 1024,
    MAX_FRAME = 16384,

    ROOT_STREAM = 1,
    REPLY_STREAM = 3,
    MAX_QUEUED_BYTES = 2 * RXPC_MAX_PAYLOAD,
};

static const uint8_t client_preface[] = "PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n";

struct outbound {
    struct outbound *next;
    uint8_t *bytes;
    size_t length;
    size_t sent;
};

struct channel {
    uint32_t id;
    bool incoming_open;
    bool outgoing_open;
    int64_t send_window;
    struct outbound *first;
    struct outbound *last;
    uint8_t *incoming;
    size_t length;
    size_t capacity;
};

struct rxpc_stream {
    rxpc_stream_write write;
    rxpc_stream_message receive;
    void *context;

    bool listener;
    bool started;
    size_t preface_remaining;

    int64_t send_window;
    uint32_t peer_initial_window;
    size_t pending;
    struct channel root;
    struct channel reply;

    size_t frame_used;
    uint8_t frame[FRAME_HEADER_SIZE + MAX_FRAME];
};

static uint32_t read_be32(const uint8_t *data)
{
    return (uint32_t)data[0] << 24 | (uint32_t)data[1] << 16 |
        (uint32_t)data[2] << 8 | data[3];
}

static void write_be32(uint8_t *data, uint32_t value)
{
    for (unsigned index = 0; index < 4; ++index)
        data[index] = (uint8_t)(value >> (24 - index * 8));
}

static int write_frame(struct rxpc_stream *stream, uint8_t type, uint8_t flags, uint32_t id,
    const void *data, size_t length)
{
    uint8_t header[FRAME_HEADER_SIZE];
    write_be32(header, (uint32_t)length << 8 | type);
    header[4] = flags;
    write_be32(header + 5, id);
    int status = stream->write(header, sizeof(header), stream->context);
    if (!status && length)
        status = stream->write(data, length, stream->context);
    return status;
}

static int update_window(struct rxpc_stream *stream, uint32_t id, uint32_t increment)
{
    uint8_t size[4];
    write_be32(size, increment);
    return write_frame(stream, FRAME_WINDOW_UPDATE, 0, id, size, sizeof(size));
}

static int drain_channel(struct rxpc_stream *stream, struct channel *channel)
{
    while (channel->outgoing_open && channel->first && stream->send_window > 0 && channel->send_window > 0) {
        struct outbound *message = channel->first;
        size_t length = message->length - message->sent;
        if (length > MAX_FRAME)
            length = MAX_FRAME;
        if (length > (size_t)stream->send_window)
            length = (size_t)stream->send_window;
        if (length > (size_t)channel->send_window)
            length = (size_t)channel->send_window;
        int status = write_frame(stream, FRAME_DATA, 0, channel->id, message->bytes + message->sent, length);
        if (status)
            return status;
        message->sent += length;
        stream->send_window -= (int64_t)length;
        channel->send_window -= (int64_t)length;
        if (message->sent == message->length) {
            channel->first = message->next;
            if (!channel->first)
                channel->last = NULL;
            stream->pending -= message->length;
            free(message->bytes);
            free(message);
        }
    }
    return 0;
}

static int drain(struct rxpc_stream *stream)
{
    int status = drain_channel(stream, &stream->reply);
    return status ? status : drain_channel(stream, &stream->root);
}

static int enqueue(struct rxpc_stream *stream, struct channel *channel, const struct rxpc_message *message)
{
    struct outbound *item = calloc(1, sizeof(*item));
    if (!item)
        return ENOMEM;
    int status = rxpc_wire_encode(message, &item->bytes, &item->length);
    if (!status && item->length > MAX_QUEUED_BYTES - stream->pending)
        status = ENOBUFS;
    if (status) {
        free(item->bytes);
        free(item);
        return status;
    }
    if (channel->last)
        channel->last->next = item;
    else
        channel->first = item;
    channel->last = item;
    stream->pending += item->length;
    return drain_channel(stream, channel);
}

static int send_greeting(struct rxpc_stream *stream, struct channel *channel, const struct rxpc_message *message)
{
    uint8_t *bytes;
    size_t length;
    int status = rxpc_wire_encode(message, &bytes, &length);
    if (status)
        return status;
    status = write_frame(stream, FRAME_HEADERS, FRAME_END_HEADERS, channel->id, NULL, 0);
    if (!status)
        status = write_frame(stream, FRAME_DATA, 0, channel->id, bytes, length);
    free(bytes);
    if (!status) {
        stream->send_window -= (int64_t)length;
        channel->send_window -= (int64_t)length;
    }
    return status;
}

static int open_channel(struct rxpc_stream *stream, struct channel *channel)
{
    xpc_object_t payload = NULL;
    uint32_t flags = RXPC_FLAG_BASE;
    if (channel->id == ROOT_STREAM) {
        payload = xpc_dictionary_create(NULL, NULL, 0);
        if (!payload)
            return ENOMEM;
    } else {
        flags |= RXPC_FLAG_HANDSHAKE;
    }

    struct rxpc_message greeting = { .flags = flags, .payload = payload };
    int status = send_greeting(stream, channel, &greeting);
    if (payload)
        xpc_release(payload);
    if (status)
        return status;
    channel->outgoing_open = true;
    return drain_channel(stream, channel);
}

struct rxpc_stream *rxpc_stream_create(bool listener, rxpc_stream_write write,
    rxpc_stream_message receive, void *context)
{
    struct rxpc_stream *stream = calloc(1, sizeof(*stream));
    if (!stream)
        return NULL;
    stream->write = write;
    stream->receive = receive;
    stream->context = context;
    stream->listener = listener;
    stream->preface_remaining = listener ? sizeof(client_preface) - 1 : 0;
    stream->peer_initial_window = DEFAULT_WINDOW;
    stream->send_window = DEFAULT_WINDOW;
    stream->root = (struct channel) { .id = ROOT_STREAM, .send_window = DEFAULT_WINDOW };
    stream->reply = (struct channel) { .id = REPLY_STREAM, .send_window = DEFAULT_WINDOW };
    return stream;
}

int rxpc_stream_start(struct rxpc_stream *stream)
{
    if (stream->started)
        return EALREADY;
    stream->started = true;
    int status = 0;
    if (!stream->listener)
        status = stream->write(client_preface, sizeof(client_preface) - 1, stream->context);
    uint8_t settings[] = { 0, SETTING_MAX_STREAMS, 0, 0, 0, 100, 0, SETTING_INITIAL_WINDOW, 0, 0, 0, 0 };
    write_be32(settings + 8, RECEIVE_WINDOW);
    if (!status)
        status = write_frame(stream, FRAME_SETTINGS, 0, 0, settings, sizeof(settings));
    if (!status)
        status = update_window(stream, 0, RECEIVE_WINDOW - DEFAULT_WINDOW);
    if (!status && !stream->listener) {
        status = open_channel(stream, &stream->root);
        if (!status)
            status = open_channel(stream, &stream->reply);
    }
    return status;
}

int rxpc_stream_send(struct rxpc_stream *stream, const struct rxpc_message *message)
{
    if (!stream->started)
        return ENOTCONN;
    struct channel *channel = message->flags & RXPC_FLAG_REPLY ? &stream->reply : &stream->root;
    return enqueue(stream, channel, message);
}

static int process_settings(struct rxpc_stream *stream, uint32_t id, uint8_t flags,
    const uint8_t *bytes, size_t length)
{
    if (id || length % 6 || (flags & FRAME_ACK && length))
        return EPROTO;
    if (flags & FRAME_ACK)
        return 0;
    for (size_t offset = 0; offset < length; offset += 6) {
        unsigned key = (unsigned)bytes[offset] << 8 | bytes[offset + 1];
        uint32_t value = read_be32(bytes + offset + 2);
        if (key == SETTING_INITIAL_WINDOW) {
            if (value > INT32_MAX)
                return EPROTO;
            int64_t difference = (int64_t)value - stream->peer_initial_window;
            if (stream->root.send_window + difference > INT32_MAX ||
                stream->reply.send_window + difference > INT32_MAX)
                return EPROTO;
            stream->root.send_window += difference;
            stream->reply.send_window += difference;
            stream->peer_initial_window = value;
        }
    }
    int status = write_frame(stream, FRAME_SETTINGS, FRAME_ACK, 0, NULL, 0);
    return status ? status : drain(stream);
}

static int process_data(struct rxpc_stream *stream, struct channel *channel,
    const uint8_t *bytes, size_t length)
{
    const size_t limit = RXPC_MAX_PAYLOAD + RXPC_HEADER_SIZE + MAX_FRAME;
    if (!channel->incoming_open || length > limit - channel->length)
        return EPROTO;
    if (channel->length + length > channel->capacity) {
        size_t capacity = channel->capacity ? channel->capacity : 256;
        while (capacity < channel->length + length && capacity <= limit / 2)
            capacity *= 2;
        if (capacity < channel->length + length)
            capacity = limit;
        uint8_t *incoming = realloc(channel->incoming, capacity);
        if (!incoming)
            return ENOMEM;
        channel->incoming = incoming;
        channel->capacity = capacity;
    }
    if (length) {
        memcpy(channel->incoming + channel->length, bytes, length);
        channel->length += length;
        int status = update_window(stream, 0, (uint32_t)length);
        if (!status)
            status = update_window(stream, channel->id, (uint32_t)length);
        if (status)
            return status;
    }

    size_t offset = 0;
    while (offset < channel->length) {
        struct rxpc_message message;
        size_t consumed;
        enum rxpc_wire_result result = rxpc_wire_decode(channel->incoming + offset,
            channel->length - offset, &message, &consumed);
        if (result == RXPC_WIRE_INCOMPLETE)
            break;
        if (result == RXPC_WIRE_INVALID)
            return EPROTO;
        if (message.payload) {
            int status = 0;
            if (xpc_get_type(message.payload) != XPC_TYPE_DICTIONARY)
                status = EPROTO;
            else if (message.flags & RXPC_FLAG_PAYLOAD)
                status = stream->receive(&message, stream->context);
            xpc_release(message.payload);
            if (status)
                return status;
        }
        offset += consumed;
    }
    if (offset) {
        channel->length -= offset;
        memmove(channel->incoming, channel->incoming + offset, channel->length);
    }
    return 0;
}

static int process_frame(struct rxpc_stream *stream)
{
    uint8_t type = stream->frame[3], flags = stream->frame[4];
    size_t length = read_be32(stream->frame) >> 8;
    uint32_t id = read_be32(stream->frame + 5) & INT32_MAX;
    const uint8_t *data = stream->frame + FRAME_HEADER_SIZE;
    struct channel *channel = NULL;
    if (id == ROOT_STREAM)
        channel = &stream->root;
    if (id == REPLY_STREAM)
        channel = &stream->reply;

    switch (type) {
    case FRAME_SETTINGS:
        return process_settings(stream, id, flags, data, length);
    case FRAME_HEADERS:
        if (!channel || flags != FRAME_END_HEADERS || length || channel->incoming_open)
            return EPROTO;
        channel->incoming_open = true;
        if (stream->listener)
            return open_channel(stream, channel);
        return 0;
    case FRAME_DATA:
        return channel && !flags ? process_data(stream, channel, data, length) : EPROTO;
    case FRAME_WINDOW_UPDATE: {
        if (length != 4)
            return EPROTO;
        if (id && !channel)
            return 0;
        int64_t *window = id ? &channel->send_window : &stream->send_window;
        uint32_t increment = read_be32(data) & INT32_MAX;
        if (!increment || *window + increment > INT32_MAX)
            return EPROTO;
        *window += increment;
        return drain(stream);
    }
    case FRAME_PING:
        if (id || length != 8)
            return EPROTO;
        return flags & FRAME_ACK ? 0 : write_frame(stream, FRAME_PING, FRAME_ACK, 0, data, length);
    case FRAME_RESET:
        return channel ? ECONNRESET : 0;
    case FRAME_GOAWAY:
        return ECONNRESET;
    default:
        return 0;
    }
}

int rxpc_stream_read(struct rxpc_stream *stream, const void *input, size_t length)
{
    const uint8_t *bytes = input;
    if (!stream->started)
        return ENOTCONN;
    if (stream->preface_remaining) {
        size_t consumed = length < stream->preface_remaining ? length : stream->preface_remaining;
        if (memcmp(bytes, client_preface + sizeof(client_preface) - 1 - stream->preface_remaining, consumed))
            return EPROTO;
        stream->preface_remaining -= consumed;
        bytes += consumed;
        length -= consumed;
    }

    while (length) {
        size_t need = FRAME_HEADER_SIZE;
        if (stream->frame_used >= FRAME_HEADER_SIZE)
            need += read_be32(stream->frame) >> 8;
        size_t chunk = need - stream->frame_used;
        if (chunk > length)
            chunk = length;
        memcpy(stream->frame + stream->frame_used, bytes, chunk);
        stream->frame_used += chunk;
        bytes += chunk;
        length -= chunk;

        if (stream->frame_used >= FRAME_HEADER_SIZE) {
            size_t payload = read_be32(stream->frame) >> 8;
            if (payload > MAX_FRAME)
                return EMSGSIZE;
            if (stream->frame_used == FRAME_HEADER_SIZE + payload) {
                int status = process_frame(stream);
                if (status)
                    return status;
                stream->frame_used = 0;
            }
        }
    }
    return 0;
}

void rxpc_stream_destroy(struct rxpc_stream *stream)
{
    if (!stream)
        return;
    struct channel *channels[] = { &stream->root, &stream->reply };
    for (size_t index = 0; index < sizeof(channels) / sizeof(*channels); ++index) {
        struct channel *channel = channels[index];
        while (channel->first) {
            struct outbound *item = channel->first;
            channel->first = item->next;
            free(item->bytes);
            free(item);
        }
        free(channel->incoming);
    }
    free(stream);
}
