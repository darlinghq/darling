/* Copyright (C) 2026 Lubos Dolezel */
#import <RemoteXPC/RemoteXPC.h>
#import <Foundation/Foundation.h>
#include <Block.h>
#include <errno.h>
#include <fcntl.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>
#include <xpc/private.h>

#include "stream.h"

@interface RXPCReply : NSObject {
    dispatch_queue_t _queue;
    xpc_handler_t _handler;
}
- (instancetype)initWithQueue:(dispatch_queue_t)queue handler:(xpc_handler_t)handler;
- (void)complete:(xpc_object_t)result;
@end

@implementation RXPCReply
- (instancetype)initWithQueue:(dispatch_queue_t)queue handler:(xpc_handler_t)handler
{
    if ((self = [super init])) {
        _queue = queue;
        dispatch_retain(queue);
        _handler = Block_copy(handler);
    }
    return self;
}

- (void)complete:(xpc_object_t)result
{
    dispatch_async(_queue, ^{ self->_handler(result); });
}

- (void)dealloc
{
    if (_handler)
        Block_release(_handler);
    if (_queue)
        dispatch_release(_queue);
    [super dealloc];
}
@end

struct rxpc_connection_state {
    int fd;
    struct rxpc_stream *stream;
    remote_service_t service;
    dispatch_queue_t queue;
    dispatch_queue_t target;
    dispatch_source_t read_source;
    dispatch_source_t write_source;
    NSMutableData *outgoing;
    size_t written;
    NSMutableDictionary *replies;
    xpc_handler_t handler;
    uint64_t connection_token;
    uint64_t version_flags;
    uint64_t next_id;
    bool closed;
};

@interface OS_xpc_remote_connection ()
- (instancetype)initWithFD:(int)fd queue:(dispatch_queue_t)queue listener:(bool)listener;
- (uint64_t)versionFlags;
- (void)setVersionFlags:(uint64_t)flags;
- (void)setTargetQueue:(dispatch_queue_t)queue;
- (instancetype)initWithService:(remote_service_t)service queue:(dispatch_queue_t)queue;
- (BOOL)configureFD:(int)fd;
- (void)setHandler:(xpc_handler_t)handler;
- (int)appendBytes:(const void *)bytes length:(size_t)length;
- (int)receiveMessage:(const struct rxpc_message *)message;
- (void)flush;
- (void)readReady;
- (void)activate;
- (void)cancel;
- (void)finish;
- (void)sendMessage:(xpc_object_t)message replyQueue:(dispatch_queue_t)queue handler:(xpc_handler_t)handler;
@end

static _Atomic uint64_t next_connection_token = 1;

static int write_output(const void *bytes, size_t length, void *context)
{
    return [(OS_xpc_remote_connection *)context appendBytes:bytes length:length];
}

static int receive_message(const struct rxpc_message *message, void *context)
{
    return [(OS_xpc_remote_connection *)context receiveMessage:message];
}

@implementation OS_xpc_remote_connection
- (instancetype)initWithFD:(int)fd queue:(dispatch_queue_t)queue listener:(bool)listener
{
    if (!(self = [super init]))
        return nil;
    _state = calloc(1, sizeof(*_state));
    if (!_state) {
        [self release];
        return nil;
    }
    _state->fd = -1;
    _state->queue = dispatch_queue_create("org.darling.remotexpc.io", DISPATCH_QUEUE_SERIAL);
    _state->target = queue ?: dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0);
    dispatch_retain(_state->target);
    _state->outgoing = [NSMutableData new];
    _state->replies = [NSMutableDictionary new];
    _state->stream = rxpc_stream_create(listener, write_output, receive_message, self);
    _state->connection_token = atomic_fetch_add_explicit(&next_connection_token, 1, memory_order_relaxed);
    _state->next_id = listener ? 2 : 1;
    if (!_state->queue || !_state->outgoing || !_state->replies || !_state->stream ||
        (fd >= 0 && ![self configureFD:fd])) {
        [self release];
        return nil;
    }
    return self;
}

- (instancetype)initWithService:(remote_service_t)service queue:(dispatch_queue_t)queue
{
    if ((self = [self initWithFD:-1 queue:queue listener:false]))
        _state->service = [service retain];
    return self;
}

- (BOOL)configureFD:(int)fd
{
    int flags = fcntl(fd, F_GETFL);
    int no_signal = 1;
    if (flags < 0 || setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &no_signal, sizeof(no_signal)) < 0 ||
        fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0)
        return NO;
    _state->fd = fd;
    return YES;
}

- (void)dealloc
{
    if (_state) {
        if (_state->fd >= 0)
            close(_state->fd);
        if (_state->handler)
            Block_release(_state->handler);
        [_state->service release];
        [_state->replies release];
        [_state->outgoing release];
        rxpc_stream_destroy(_state->stream);
        if (_state->target)
            dispatch_release(_state->target);
        if (_state->queue)
            dispatch_release(_state->queue);
        free(_state);
    }
    [super dealloc];
}

- (uint64_t)versionFlags
{
    return _state->version_flags;
}

- (void)setVersionFlags:(uint64_t)flags
{
    _state->version_flags = flags;
}

- (void)setTargetQueue:(dispatch_queue_t)queue
{
    dispatch_queue_t target = queue ?: dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0);
    dispatch_retain(target);
    dispatch_queue_t old = _state->target;
    _state->target = target;
    if (old)
        dispatch_release(old);
}

- (void)setHandler:(xpc_handler_t)handler
{
    dispatch_async(_state->queue, ^{
        if (self->_state->handler)
            Block_release(self->_state->handler);
        self->_state->handler = handler ? Block_copy(handler) : NULL;
    });
}

- (void)activate
{
    dispatch_async(_state->queue, ^{
        struct rxpc_connection_state *state = self->_state;
        if (state->closed || state->read_source)
            return;
        if (state->service) {
            int fd = remote_service_create_connected_socket(state->service);
            if (fd < 0 || ![self configureFD:fd]) {
                if (fd >= 0)
                    close(fd);
                [self finish];
                return;
            }
        }
        if (rxpc_stream_start(state->stream)) {
            [self finish];
            return;
        }
        state->read_source = dispatch_source_create(DISPATCH_SOURCE_TYPE_READ,
            (uintptr_t)state->fd, 0, state->queue);
        if (!state->read_source) {
            [self finish];
            return;
        }
        dispatch_source_set_event_handler(state->read_source, ^{ [self readReady]; });
        dispatch_resume(state->read_source);
        [self flush];
    });
}

- (void)cancel
{
    dispatch_async(_state->queue, ^{ [self finish]; });
}

- (void)finish
{
    if (_state->closed)
        return;
    _state->closed = true;
    if (_state->read_source) {
        dispatch_source_cancel(_state->read_source);
        dispatch_release(_state->read_source);
        _state->read_source = NULL;
    }
    if (_state->write_source) {
        dispatch_source_cancel(_state->write_source);
        dispatch_release(_state->write_source);
        _state->write_source = NULL;
    }
    if (_state->fd >= 0) {
        close(_state->fd);
        _state->fd = -1;
    }
    for (RXPCReply *reply in [_state->replies allValues])
        [reply complete:XPC_ERROR_CONNECTION_INVALID];
    [_state->replies removeAllObjects];
    if (_state->handler) {
        xpc_handler_t handler = _state->handler;
        dispatch_async(_state->target, ^{ handler(XPC_ERROR_CONNECTION_INVALID); });
        Block_release(_state->handler);
        _state->handler = NULL;
    }
}

- (int)appendBytes:(const void *)bytes length:(size_t)length
{
    if (length > 2 * RXPC_MAX_PAYLOAD - ([_state->outgoing length] - _state->written))
        return ENOBUFS;
    if (_state->written > RXPC_MAX_PAYLOAD) {
        [_state->outgoing replaceBytesInRange:NSMakeRange(0, _state->written) withBytes:NULL length:0];
        _state->written = 0;
    }
    [_state->outgoing appendBytes:bytes length:length];
    return 0;
}

- (void)flush
{
    if (_state->closed)
        return;
    const uint8_t *bytes = [_state->outgoing bytes];
    size_t length = [_state->outgoing length];
    while (_state->written < length) {
        ssize_t size = send(_state->fd, bytes + _state->written, length - _state->written, 0);
        if (size > 0) {
            _state->written += (size_t)size;
            continue;
        }
        if (size < 0 && errno == EINTR)
            continue;
        if (size < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            if (!_state->write_source) {
                _state->write_source = dispatch_source_create(DISPATCH_SOURCE_TYPE_WRITE,
                    (uintptr_t)_state->fd, 0, _state->queue);
                if (!_state->write_source) {
                    [self finish];
                    return;
                }
                dispatch_source_set_event_handler(_state->write_source, ^{ [self flush]; });
                dispatch_resume(_state->write_source);
            }
            return;
        }
        [self finish];
        return;
    }
    [_state->outgoing setLength:0];
    _state->written = 0;
    if (_state->write_source) {
        dispatch_source_cancel(_state->write_source);
        dispatch_release(_state->write_source);
        _state->write_source = NULL;
    }
}

- (void)readReady
{
    if (_state->closed)
        return;
    uint8_t bytes[16384];
    for (;;) {
        ssize_t length = recv(_state->fd, bytes, sizeof(bytes), 0);
        if (length > 0) {
            if (rxpc_stream_read(_state->stream, bytes, (size_t)length)) {
                [self finish];
                return;
            }
            [self flush];
            if (_state->closed)
                return;
            continue;
        }
        if (length < 0 && errno == EINTR)
            continue;
        if (length < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
            return;
        [self finish];
        return;
    }
}

- (int)receiveMessage:(const struct rxpc_message *)message
{
    if (message->flags & RXPC_FLAG_REPLY) {
        NSNumber *key = [NSNumber numberWithUnsignedLongLong:message->identifier];
        RXPCReply *reply = [_state->replies objectForKey:key];
        [reply complete:message->payload];
        [_state->replies removeObjectForKey:key];
        return 0;
    }
    if (message->flags & RXPC_FLAG_EXPECT_REPLY)
        _xpc_dictionary_set_remote_reply_token(message->payload, _state->connection_token, message->identifier);
    xpc_handler_t handler = _state->handler;
    if (handler) {
        xpc_object_t payload = message->payload;
        dispatch_async(_state->target, ^{ handler(payload); });
    }
    return 0;
}

- (void)sendMessage:(xpc_object_t)message replyQueue:(dispatch_queue_t)queue handler:(xpc_handler_t)handler
{
    RXPCReply *reply = handler ? [[RXPCReply alloc] initWithQueue:(queue ?: _state->target) handler:handler] : nil;
    dispatch_async(_state->queue, ^{
        struct rxpc_connection_state *state = self->_state;
        if (state->closed || xpc_get_type(message) != XPC_TYPE_DICTIONARY || [state->replies count] >= 1024) {
            [reply complete:XPC_ERROR_CONNECTION_INVALID];
            return;
        }
        struct rxpc_message envelope = { .flags = RXPC_FLAG_BASE | RXPC_FLAG_PAYLOAD, .payload = message };
        if (_xpc_dictionary_take_remote_reply_token(message, state->connection_token, &envelope.identifier)) {
            if (reply) {
                [reply complete:XPC_ERROR_CONNECTION_INVALID];
                return;
            }
            envelope.flags |= RXPC_FLAG_REPLY;
        } else {
            envelope.identifier = state->next_id;
            state->next_id += 2;
            if (reply)
                envelope.flags |= RXPC_FLAG_EXPECT_REPLY;
        }
        int status = rxpc_stream_send(state->stream, &envelope);
        if (status) {
            [reply complete:XPC_ERROR_CONNECTION_INVALID];
            if (status != ENOTSUP && status != EMSGSIZE && status != ENOTCONN) {
                [self finish];
                return;
            }
        } else if (reply) {
            [state->replies setObject:reply forKey:[NSNumber numberWithUnsignedLongLong:envelope.identifier]];
        }
        [self flush];
    });
    [reply release];
}
@end

xpc_remote_connection_t xpc_remote_connection_create_with_connected_fd(int fd, dispatch_queue_t queue,
    uint64_t version_flags, uint64_t connection_mode)
{
    if (fd < 0) {
        errno = EBADF;
        return nil;
    }
    xpc_remote_connection_t connection = [[OS_xpc_remote_connection alloc] initWithFD:fd queue:queue
        listener:(connection_mode & 1) != 0];
    [connection setVersionFlags:version_flags];
    return connection;
}

xpc_remote_connection_t xpc_remote_connection_create_with_remote_service(remote_service_t service,
    dispatch_queue_t queue)
{
    if (!service) {
        errno = EINVAL;
        return nil;
    }
    xpc_object_t properties = remote_service_copy_properties(service);
    bool uses_remotexpc = properties && xpc_dictionary_get_bool(properties, "UsesRemoteXPC");
    if (properties)
        xpc_release(properties);
    if (!uses_remotexpc) {
        errno = ENOTSUP;
        return nil;
    }
    return [[OS_xpc_remote_connection alloc] initWithService:service queue:queue];
}

void xpc_remote_connection_set_event_handler(xpc_remote_connection_t connection, xpc_handler_t handler)
{
    [connection setHandler:handler];
}

void xpc_remote_connection_activate(xpc_remote_connection_t connection)
{
    [connection activate];
}

void xpc_remote_connection_cancel(xpc_remote_connection_t connection)
{
    [connection cancel];
}

void xpc_remote_connection_send_message(xpc_remote_connection_t connection, xpc_object_t message)
{
    [connection sendMessage:message replyQueue:NULL handler:NULL];
}

void xpc_remote_connection_send_message_with_reply(xpc_remote_connection_t connection, xpc_object_t message,
    dispatch_queue_t reply_queue, xpc_handler_t handler)
{
    [connection sendMessage:message replyQueue:reply_queue handler:handler];
}

xpc_object_t xpc_remote_connection_send_message_with_reply_sync(xpc_remote_connection_t connection,
    xpc_object_t message)
{
    if (!connection)
        return xpc_retain(XPC_ERROR_CONNECTION_INVALID);
    dispatch_semaphore_t completed = dispatch_semaphore_create(0);
    if (!completed)
        return xpc_retain(XPC_ERROR_CONNECTION_INVALID);
    __block xpc_object_t result;
    xpc_remote_connection_send_message_with_reply(connection, message,
        dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^(xpc_object_t reply) {
        result = xpc_retain(reply);
        dispatch_semaphore_signal(completed);
    });
    dispatch_semaphore_wait(completed, DISPATCH_TIME_FOREVER);
    dispatch_release(completed);
    return result;
}

uint64_t xpc_remote_connection_get_version_flags(xpc_remote_connection_t connection)
{
    return connection ? [connection versionFlags] : 0;
}

void xpc_remote_connection_set_target_queue(xpc_remote_connection_t connection, dispatch_queue_t queue)
{
    [connection setTargetQueue:queue];
}

// Stubs: the signatures of these are not documented and are not established, and the behaviour behind them (an
// address string of the peer, the version a remote service announced, a listener for a named service, a connected
// pair for in-process tests) is not provided, so they report nothing or fail.
const char *xpc_remote_connection_copy_remote_address_string(xpc_remote_connection_t connection)
{
    (void)connection;
    return NULL;
}

uint64_t xpc_remote_connection_get_remote_service_version(xpc_remote_connection_t connection)
{
    (void)connection;
    return 0;
}

xpc_remote_connection_t xpc_remote_connection_create_remote_service_listener(const char *name,
    dispatch_queue_t queue, uint64_t flags)
{
    (void)name;
    (void)queue;
    (void)flags;
    errno = ENOTSUP;
    return nil;
}

int xpc_remote_connection_create_connected_pair(xpc_remote_connection_t *first, xpc_remote_connection_t *second,
    dispatch_queue_t queue)
{
    (void)queue;
    if (first)
        *first = nil;
    if (second)
        *second = nil;
    errno = ENOTSUP;
    return -1;
}

// Stub: the XPC type object that the framework's connections would have; it is only a unique address here, as
// xpc_get_type does not return it for these connections.
const char _xpc_type_remote_connection[64];
