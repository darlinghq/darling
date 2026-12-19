/* Copyright (C) 2026 Lubos Dolezel */
#include "../src/wire.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
        exit(1); \
    } \
} while (0)

/* Request payload from the native socket-pair reference test. */
static const uint8_t native_request[] = {
    0x92, 0x0b, 0xb0, 0x29, 0x01, 0x01, 0x01, 0x00,
    0x2c, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x42, 0x37, 0x13, 0x42, 0x05, 0x00, 0x00, 0x00,
    0x00, 0xf0, 0x00, 0x00, 0x1c, 0x00, 0x00, 0x00,
    0x01, 0x00, 0x00, 0x00, 'r', 'e', 'q', 'u',
    'e', 's', 't', 0x00, 0x00, 0x90, 0x00, 0x00,
    0x06, 0x00, 0x00, 0x00, 'p', 'r', 'o', 'b',
    'e', 0x00, 0x00, 0x00,
};

int main(void)
{
    size_t size;
    struct rxpc_message decoded;
    for (size_t length = 0; length < sizeof(native_request); ++length)
        CHECK(rxpc_wire_decode(native_request, length, &decoded, &size) == RXPC_WIRE_INCOMPLETE);
    CHECK(rxpc_wire_decode(native_request, sizeof(native_request), &decoded, &size) == RXPC_WIRE_COMPLETE);
    CHECK(size == sizeof(native_request));
    CHECK(decoded.identifier == 1 && decoded.flags == (RXPC_FLAG_BASE | RXPC_FLAG_PAYLOAD | RXPC_FLAG_EXPECT_REPLY));
    CHECK(xpc_get_type(decoded.payload) == XPC_TYPE_DICTIONARY);
    CHECK(strcmp(xpc_dictionary_get_string(decoded.payload, "request"), "probe") == 0);

    uint8_t *encoded;
    CHECK(rxpc_wire_encode(&decoded, &encoded, &size) == 0);
    CHECK(size == sizeof(native_request) && memcmp(encoded, native_request, size) == 0);
    xpc_release(decoded.payload);

    encoded[8] = 0xff;
    encoded[12] = 0xff;
    CHECK(rxpc_wire_decode(encoded, size, &decoded, &size) == RXPC_WIRE_INVALID);
    memcpy(encoded, native_request, sizeof(native_request));
    encoded[36] = 0x20;
    CHECK(rxpc_wire_decode(encoded, sizeof(native_request), &decoded, &size) == RXPC_WIRE_INVALID);
    memcpy(encoded, native_request, sizeof(native_request));
    encoded[64] = 'x';
    encoded[65] = 'y';
    CHECK(rxpc_wire_decode(encoded, sizeof(native_request), &decoded, &size) == RXPC_WIRE_INVALID);
    free(encoded);

    xpc_object_t array = xpc_array_create(NULL, 0);
    xpc_object_t value = xpc_bool_create(true);
    xpc_array_append_value(array, value);
    xpc_release(value);
    value = xpc_int64_create(-11);
    xpc_array_append_value(array, value);
    xpc_release(value);
    xpc_object_t dictionary = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_value(dictionary, "array", array);
    xpc_release(array);
    xpc_dictionary_set_double(dictionary, "double", 0.125);
    xpc_dictionary_set_data(dictionary, "data", "abc", 3);
    xpc_dictionary_set_uint64(dictionary, "integer", UINT64_MAX);
    struct rxpc_message message = { RXPC_FLAG_BASE | RXPC_FLAG_PAYLOAD, 23, dictionary };

    CHECK(rxpc_wire_encode(&message, &encoded, &size) == 0);
    CHECK(rxpc_wire_decode(encoded, size, &decoded, &size) == RXPC_WIRE_COMPLETE);
    CHECK(decoded.identifier == 23);
    CHECK(xpc_dictionary_get_uint64(decoded.payload, "integer") == UINT64_MAX);
    CHECK(xpc_dictionary_get_double(decoded.payload, "double") == 0.125);
    size_t data_size;
    const void *data = xpc_dictionary_get_data(decoded.payload, "data", &data_size);
    CHECK(data != NULL && data_size == 3 && memcmp(data, "abc", data_size) == 0);
    array = xpc_dictionary_get_value(decoded.payload, "array");
    CHECK(xpc_array_get_count(array) == 2 && xpc_array_get_bool(array, 0));
    CHECK(xpc_array_get_int64(array, 1) == -11);
    xpc_release(decoded.payload);
    xpc_release(dictionary);
    free(encoded);
    puts("PASS native RemoteXPC request bytes, nested objects and bounded payload reads");
}
