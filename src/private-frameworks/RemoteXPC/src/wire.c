/* Copyright (C) 2026 Lubos Dolezel */
#include "wire.h"

#include <errno.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

enum {
    WRAPPER_MAGIC = 0x29b00b92,
    PAYLOAD_MAGIC = 0x42133742,
    PAYLOAD_VERSION = 5,

    WIRE_NULL = 0x1000,
    WIRE_BOOL = 0x2000,
    WIRE_INT64 = 0x3000,
    WIRE_UINT64 = 0x4000,
    WIRE_DOUBLE = 0x5000,
    WIRE_DATE = 0x7000,
    WIRE_DATA = 0x8000,
    WIRE_STRING = 0x9000,
    WIRE_UUID = 0xa000,
    WIRE_ARRAY = 0xe000,
    WIRE_DICTIONARY = 0xf000,

    MAX_DEPTH = 64,
    MAX_CONTAINER_ITEMS = 4096,
};

struct writer {
    uint8_t *bytes;
    size_t length;
    size_t capacity;
    int error;
};

struct reader {
    const uint8_t *bytes;
    size_t remaining;
};

static uint32_t read_le32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 |
        (uint32_t)bytes[2] << 16 | (uint32_t)bytes[3] << 24;
}

static uint64_t read_le64(const uint8_t *bytes)
{
    return read_le32(bytes) | (uint64_t)read_le32(bytes + 4) << 32;
}

static void write_le32(uint8_t *bytes, uint32_t value)
{
    for (unsigned index = 0; index < 4; ++index)
        bytes[index] = (uint8_t)(value >> (index * 8));
}

static void write_le64(uint8_t *bytes, uint64_t value)
{
    write_le32(bytes, (uint32_t)value);
    write_le32(bytes + 4, (uint32_t)(value >> 32));
}

static size_t padded_size(size_t length)
{
    return (length + 3) & ~(size_t)3;
}

static uint8_t *reserve(struct writer *writer, size_t length)
{
    const size_t limit = RXPC_MAX_PAYLOAD + RXPC_HEADER_SIZE;
    if (writer->error)
        return NULL;
    if (length > limit - writer->length) {
        writer->error = EMSGSIZE;
        return NULL;
    }
    const size_t needed = writer->length + length;
    if (needed > writer->capacity) {
        size_t capacity = writer->capacity ? writer->capacity : 256;
        while (capacity < needed && capacity <= limit / 2)
            capacity *= 2;
        if (capacity < needed)
            capacity = limit;
        uint8_t *bytes = realloc(writer->bytes, capacity);
        if (!bytes) {
            writer->error = ENOMEM;
            return NULL;
        }
        writer->bytes = bytes;
        writer->capacity = capacity;
    }
    uint8_t *region = writer->bytes + writer->length;
    writer->length = needed;
    return region;
}

static bool put32(struct writer *writer, uint32_t value)
{
    uint8_t *bytes = reserve(writer, 4);
    if (!bytes)
        return false;
    write_le32(bytes, value);
    return true;
}

static bool put64(struct writer *writer, uint64_t value)
{
    uint8_t *bytes = reserve(writer, 8);
    if (!bytes)
        return false;
    write_le64(bytes, value);
    return true;
}

static bool put_bytes(struct writer *writer, const void *input, size_t length)
{
    if (length > RXPC_MAX_PAYLOAD) {
        writer->error = EMSGSIZE;
        return false;
    }
    size_t padded = padded_size(length);
    uint8_t *bytes = reserve(writer, padded);
    if (!bytes)
        return false;
    if (length)
        memcpy(bytes, input, length);
    memset(bytes + length, 0, padded - length);
    return true;
}

static bool put_object(struct writer *writer, xpc_object_t object, unsigned depth);

static bool put_container(struct writer *writer, xpc_object_t object, bool dictionary, unsigned depth)
{
    size_t count = dictionary ? xpc_dictionary_get_count(object) : xpc_array_get_count(object);
    if (count > MAX_CONTAINER_ITEMS) {
        writer->error = EMSGSIZE;
        return false;
    }

    size_t length_offset = writer->length;
    if (!put32(writer, 0) || !put32(writer, (uint32_t)count))
        return false;

    if (dictionary) {
        bool written = xpc_dictionary_apply(object, ^bool(const char *key, xpc_object_t value) {
            return put_bytes(writer, key, strlen(key) + 1) && put_object(writer, value, depth + 1);
        });
        if (!written)
            return false;
    } else {
        for (size_t index = 0; index < count; ++index) {
            if (!put_object(writer, xpc_array_get_value(object, index), depth + 1))
                return false;
        }
    }

    write_le32(writer->bytes + length_offset, (uint32_t)(writer->length - length_offset - 4));
    return true;
}

static bool put_object(struct writer *writer, xpc_object_t object, unsigned depth)
{
    if (depth >= MAX_DEPTH) {
        writer->error = EMSGSIZE;
        return false;
    }
    xpc_type_t type = xpc_get_type(object);
    if (type == XPC_TYPE_NULL)
        return put32(writer, WIRE_NULL);
    if (type == XPC_TYPE_BOOL)
        return put32(writer, WIRE_BOOL) && put32(writer, xpc_bool_get_value(object));
    if (type == XPC_TYPE_INT64)
        return put32(writer, WIRE_INT64) && put64(writer, (uint64_t)xpc_int64_get_value(object));
    if (type == XPC_TYPE_UINT64)
        return put32(writer, WIRE_UINT64) && put64(writer, xpc_uint64_get_value(object));
    if (type == XPC_TYPE_DOUBLE) {
        double value = xpc_double_get_value(object);
        uint64_t bits;
        memcpy(&bits, &value, sizeof(bits));
        return put32(writer, WIRE_DOUBLE) && put64(writer, bits);
    }
    if (type == XPC_TYPE_DATE)
        return put32(writer, WIRE_DATE) && put64(writer, (uint64_t)xpc_date_get_value(object));
    if (type == XPC_TYPE_DATA || type == XPC_TYPE_STRING) {
        bool string = type == XPC_TYPE_STRING;
        size_t length = string ? xpc_string_get_length(object) + 1 : xpc_data_get_length(object);
        const void *data = string ? (const void *)xpc_string_get_string_ptr(object) : xpc_data_get_bytes_ptr(object);
        if (length <= RXPC_MAX_PAYLOAD)
            return put32(writer, string ? WIRE_STRING : WIRE_DATA) &&
                put32(writer, (uint32_t)length) && put_bytes(writer, data, length);
        writer->error = EMSGSIZE;
        return false;
    }
    if (type == XPC_TYPE_UUID)
        return put32(writer, WIRE_UUID) && put_bytes(writer, xpc_uuid_get_bytes(object), 16);
    if (type == XPC_TYPE_ARRAY || type == XPC_TYPE_DICTIONARY) {
        bool dictionary = type == XPC_TYPE_DICTIONARY;
        return put32(writer, dictionary ? WIRE_DICTIONARY : WIRE_ARRAY) &&
            put_container(writer, object, dictionary, depth);
    }
    writer->error = ENOTSUP;
    return false;
}

static const uint8_t *take(struct reader *reader, size_t size)
{
    if (size > reader->remaining)
        return NULL;
    const uint8_t *bytes = reader->bytes;
    reader->bytes += size;
    reader->remaining -= size;
    return bytes;
}

static bool take32(struct reader *reader, uint32_t *value)
{
    const uint8_t *bytes = take(reader, 4);
    if (!bytes)
        return false;
    *value = read_le32(bytes);
    return true;
}

static xpc_object_t take_object(struct reader *reader, unsigned depth);

static xpc_object_t take_container(struct reader *reader, bool dictionary, unsigned depth)
{
    uint32_t size;
    if (!take32(reader, &size))
        return NULL;
    const uint8_t *bytes = take(reader, size);
    if (!bytes)
        return NULL;
    struct reader items = { bytes, size };
    uint32_t count;
    if (!take32(&items, &count) || count > MAX_CONTAINER_ITEMS ||
        count > items.remaining / (dictionary ? 8 : 4))
        return NULL;

    xpc_object_t object = dictionary ? xpc_dictionary_create(NULL, NULL, 0) : xpc_array_create(NULL, 0);
    if (!object)
        return NULL;
    for (uint32_t index = 0; index < count; ++index) {
        const char *key = NULL;
        if (dictionary) {
            const uint8_t *end = memchr(items.bytes, '\0', items.remaining);
            if (!end)
                goto invalid;
            key = (const char *)take(&items, padded_size((size_t)(end - items.bytes) + 1));
            if (!key || xpc_dictionary_get_value(object, key))
                goto invalid;
        }
        xpc_object_t value = take_object(&items, depth + 1);
        if (!value)
            goto invalid;
        if (dictionary)
            xpc_dictionary_set_value(object, key, value);
        else
            xpc_array_append_value(object, value);
        xpc_release(value);
    }
    if (!items.remaining)
        return object;

invalid:
    xpc_release(object);
    return NULL;
}

static xpc_object_t take_object(struct reader *reader, unsigned depth)
{
    uint32_t type, length;
    if (depth >= MAX_DEPTH || !take32(reader, &type))
        return NULL;
    switch (type) {
    case WIRE_NULL:
        return xpc_null_create();
    case WIRE_BOOL:
        return take32(reader, &length) && length <= 1 ? xpc_bool_create(length != 0) : NULL;
    case WIRE_INT64:
    case WIRE_UINT64:
    case WIRE_DATE:
    case WIRE_DOUBLE: {
        const uint8_t *data = take(reader, 8);
        if (!data)
            return NULL;
        uint64_t bits = read_le64(data);
        if (type == WIRE_UINT64)
            return xpc_uint64_create(bits);
        if (type == WIRE_DOUBLE) {
            double value;
            memcpy(&value, &bits, sizeof(value));
            return xpc_double_create(value);
        }
        int64_t value;
        memcpy(&value, &bits, sizeof(value));
        return type == WIRE_DATE ? xpc_date_create(value) : xpc_int64_create(value);
    }
    case WIRE_DATA:
    case WIRE_STRING: {
        if (!take32(reader, &length) || length > RXPC_MAX_PAYLOAD)
            return NULL;
        const uint8_t *data = take(reader, padded_size(length));
        if (!data)
            return NULL;
        if (type == WIRE_DATA)
            return xpc_data_create(data, length);
        if (!length || memchr(data, '\0', length) != data + length - 1)
            return NULL;
        return xpc_string_create((const char *)data);
    }
    case WIRE_UUID: {
        const uint8_t *data = take(reader, 16);
        return data ? xpc_uuid_create(data) : NULL;
    }
    case WIRE_ARRAY:
    case WIRE_DICTIONARY:
        return take_container(reader, type == WIRE_DICTIONARY, depth);
    default:
        return NULL;
    }
}

int rxpc_wire_encode(const struct rxpc_message *message, uint8_t **bytes, size_t *length)
{
    struct writer writer = { 0 };
    if (!reserve(&writer, RXPC_HEADER_SIZE) ||
        (message->payload && (!put32(&writer, PAYLOAD_MAGIC) || !put32(&writer, PAYLOAD_VERSION) ||
            !put_object(&writer, message->payload, 0)))) {
        int error = writer.error ? writer.error : EINVAL;
        free(writer.bytes);
        return error;
    }
    write_le32(writer.bytes, WRAPPER_MAGIC);
    write_le32(writer.bytes + 4, message->flags);
    write_le64(writer.bytes + 8, writer.length - RXPC_HEADER_SIZE);
    write_le64(writer.bytes + 16, message->identifier);
    *bytes = writer.bytes;
    *length = writer.length;
    return 0;
}

enum rxpc_wire_result rxpc_wire_decode(const uint8_t *bytes, size_t length,
    struct rxpc_message *message, size_t *consumed)
{
    if (length < RXPC_HEADER_SIZE)
        return RXPC_WIRE_INCOMPLETE;
    uint64_t payload_size = read_le64(bytes + 8);
    if (read_le32(bytes) != WRAPPER_MAGIC || payload_size > RXPC_MAX_PAYLOAD)
        return RXPC_WIRE_INVALID;

    size_t size = RXPC_HEADER_SIZE + (size_t)payload_size;
    if (length < size)
        return RXPC_WIRE_INCOMPLETE;

    xpc_object_t payload = NULL;
    if (payload_size) {
        struct reader payload_bytes = { bytes + RXPC_HEADER_SIZE, (size_t)payload_size };
        uint32_t magic, version;
        if (!take32(&payload_bytes, &magic) || magic != PAYLOAD_MAGIC ||
            !take32(&payload_bytes, &version) || version != PAYLOAD_VERSION)
            return RXPC_WIRE_INVALID;
        payload = take_object(&payload_bytes, 0);
        if (!payload)
            return RXPC_WIRE_INVALID;
        if (payload_bytes.remaining) {
            xpc_release(payload);
            return RXPC_WIRE_INVALID;
        }
    }

    *message = (struct rxpc_message) {
        .flags = read_le32(bytes + 4),
        .identifier = read_le64(bytes + 16),
        .payload = payload,
    };
    *consumed = size;
    return RXPC_WIRE_COMPLETE;
}
