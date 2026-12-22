/* Copyright (C) 2026 Lubos Dolezel */
#include "../src/stream.h"

#include <dispatch/dispatch.h>
#include <dlfcn.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
        exit(1); \
    } \
} while (0)

enum { PROBE_SIZE = 98304 };

struct probe {
    int fd;
    struct rxpc_stream *stream;
    bool listener;
    bool received;
};

static int write_bytes(const void *buffer, size_t length, void *context)
{
    struct probe *probe = context;
    const uint8_t *bytes = buffer;
    while (length) {
        ssize_t size = write(probe->fd, bytes, length);
        if (size < 0 && errno == EINTR)
            continue;
        if (size <= 0)
            return errno ? errno : EIO;
        length -= (size_t)size;
        bytes += size;
    }
    return 0;
}

static int receive_message(const struct rxpc_message *message, void *context)
{
    struct probe *probe = context;
    if (probe->listener) {
        size_t length = 0;
        CHECK(xpc_dictionary_get_data(message->payload, "request", &length));
        CHECK(length == PROBE_SIZE && message->flags & RXPC_FLAG_EXPECT_REPLY);
        xpc_object_t body = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_uint64(body, "received", length);
        struct rxpc_message reply = { RXPC_FLAG_BASE | RXPC_FLAG_PAYLOAD | RXPC_FLAG_REPLY, message->identifier, body };
        CHECK(rxpc_stream_send(probe->stream, &reply) == 0);
        xpc_release(body);
    } else {
        CHECK(message->flags & RXPC_FLAG_REPLY);
        CHECK(message->identifier == 1 && xpc_dictionary_get_uint64(message->payload, "received") == PROBE_SIZE);
    }
    probe->received = true;
    return 0;
}

int main(int argc, char **argv)
{
    alarm(12);
    signal(SIGPIPE, SIG_IGN);
    struct probe probe = { .listener = argc == 2 && strcmp(argv[1], "listener") == 0 };
    int pair[2];
    CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0);
    probe.fd = pair[0];

    void *lib = dlopen("/System/Library/PrivateFrameworks/RemoteXPC.framework/Versions/A/RemoteXPC", RTLD_LOCAL | RTLD_NOW);
    CHECK(lib);
    void *(*create)(int, dispatch_queue_t, uint64_t, uint64_t) = dlsym(lib, "xpc_remote_connection_create_with_connected_fd");
    void (*set_handler)(void *, xpc_handler_t) = dlsym(lib, "xpc_remote_connection_set_event_handler");
    void (*activate)(void *) = dlsym(lib, "xpc_remote_connection_activate");
    void (*cancel)(void *) = dlsym(lib, "xpc_remote_connection_cancel");
    void (*send_message)(void *, xpc_object_t) = dlsym(lib, "xpc_remote_connection_send_message");
    void (*send_reply)(void *, xpc_object_t, dispatch_queue_t, xpc_handler_t) =
        dlsym(lib, "xpc_remote_connection_send_message_with_reply");
    CHECK(create && set_handler && activate && cancel && send_message && send_reply);

    dispatch_queue_t queue = dispatch_queue_create("org.darling.remotexpc.native-peer", DISPATCH_QUEUE_SERIAL);
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    void *native = create(pair[1], queue, UINT64_C(0x0100000000000006), probe.listener ? 0 : 1);
    CHECK(native);
    set_handler(native, ^(xpc_object_t event) {
        if (xpc_get_type(event) != XPC_TYPE_DICTIONARY)
            return;
        size_t length = 0;
        if (!xpc_dictionary_get_data(event, "request", &length)) return;
        if (!length)
            return;
        CHECK(length == PROBE_SIZE);
        xpc_object_t reply = xpc_dictionary_create_reply(event);
        CHECK(reply);
        xpc_dictionary_set_uint64(reply, "received", length);
        send_message(native, reply);
        xpc_release(reply);
        dispatch_semaphore_signal(done);
    });
    activate(native);
    probe.stream = rxpc_stream_create(probe.listener, write_bytes, receive_message, &probe);
    CHECK(probe.stream && rxpc_stream_start(probe.stream) == 0);

    uint8_t *payload = calloc(1, PROBE_SIZE);
    CHECK(payload);
    xpc_object_t body = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_data(body, "request", payload, PROBE_SIZE);
    free(payload);
    if (probe.listener) {
        send_reply(native, body, queue, ^(xpc_object_t event) {
            CHECK(xpc_get_type(event) == XPC_TYPE_DICTIONARY);
            CHECK(xpc_dictionary_get_uint64(event, "received") == PROBE_SIZE);
            dispatch_semaphore_signal(done);
        });
    } else {
        struct rxpc_message message = { RXPC_FLAG_BASE | RXPC_FLAG_PAYLOAD | RXPC_FLAG_EXPECT_REPLY, 1, body };
        CHECK(rxpc_stream_send(probe.stream, &message) == 0);
    }
    xpc_release(body);
    while (!probe.received) {
        struct pollfd fd = { .fd = probe.fd, .events = POLLIN };
        CHECK(poll(&fd, 1, 2000) > 0);
        uint8_t bytes[3997];
        ssize_t size = read(fd.fd, bytes, sizeof(bytes));
        CHECK(size > 0);
        int status = rxpc_stream_read(probe.stream, bytes, (size_t)size);
        if (status)
            fprintf(stderr, "stream read: %s\n", strerror(status));
        CHECK(status == 0);
    }

    CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC)) == 0);
    cancel(native);
    rxpc_stream_destroy(probe.stream);
    close(probe.fd);
    printf("PASS fragmented, flow-controlled RemoteXPC request and reply as %s\n",
        probe.listener ? "listener" : "client");
}
