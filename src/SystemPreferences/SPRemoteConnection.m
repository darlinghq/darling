/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import "SPRemoteConnection.h"
#import <AppKit/AppKit.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

enum {
    SPRQueueMessages = 128, SPRQueueBytes = 2 * SPRMaxPayload, SPRQueuePixels = 2 * SPRMaxSharedBytes,
    // Input for a peer that does not read is given up before the queue is full, pointer motion first.
    SPRQueueMotion = 32, SPRQueueInput = 96
};

struct SPRPacket {
    SPRPacket *next;
    SPRHeader header;
    int fd;
    void *pixels;
    size_t pixelBytes;
    uint8_t bytes[];
};

typedef struct {
    SPRPacket *head, *tail;
    size_t count, bytes, pixels;
} SPRQueue;

typedef struct {
    int fd;
    uint32_t capacity;
} SPRBacking;

struct SPRChannel {
    pthread_mutex_t lock;
    int socket, wake[2];
    bool stopped, finished, paused;
    SPRDirection direction;
    uint32_t sent, received;
    SPRQueue incoming, outgoing;
    CFRunLoopSourceRef source;
    CFRunLoopRef loop;
    SPRBacking backing[SPRMaxSurface];
};

static SPRPacket *Packet(size_t size)
{
    SPRPacket *p = calloc(1, sizeof(*p) + SPRHeaderSize + size);
    if (p != NULL)
        p->fd = -1;
    return p;
}

static void FreePacket(SPRPacket *packet)
{
    if (packet == NULL)
        return;
    if (packet->fd >= 0)
        close(packet->fd);
    free(packet->pixels);
    free(packet);
}

static bool Fits(const SPRQueue *queue, size_t bytes, size_t pixels)
{
    return queue->count < SPRQueueMessages && queue->bytes + bytes <= SPRQueueBytes &&
        queue->pixels + pixels <= SPRQueuePixels;
}

static bool IsMotion(const SPRPacket *packet)
{
    if (packet->header.type == SPRScroll)
        return true;
    if (packet->header.type != SPRPointer)
        return false;
    SPRReader r = SPRRead(packet->bytes + SPRHeaderSize, packet->header.length);
    SPRReadWord(&r);
    uint32_t kind = SPRReadWord(&r);
    return kind == SPRMouseMove || kind == SPRMouseDrag || kind == SPRRightDrag || kind == SPROtherDrag;
}

static bool IsInput(const SPRPacket *packet)
{
    switch (packet->header.type) {
    case SPRPointer: case SPRScroll: case SPRKey: case SPREdit: case SPRText:
        return true;
    default:
        return false;
    }
}

// The last waiting packet takes the newer values when both are the same kind of pointer motion on one surface, or say
// where one surface is.
static bool Coalesce(SPRQueue *queue, const SPRPacket *packet)
{
    SPRPacket *last = queue->tail;
    if (last == NULL || last->header.type != packet->header.type)
        return false;
    bool motion = packet->header.type == SPRPointer && IsMotion(packet);
    if ((!motion && packet->header.type != SPRViewport) || memcmp(last->bytes + SPRHeaderSize,
        packet->bytes + SPRHeaderSize, (motion ? 2 : 1) * sizeof(uint32_t)) != 0)
        return false;
    memcpy(last->bytes + SPRHeaderSize, packet->bytes + SPRHeaderSize, packet->header.length);
    return true;
}

static bool QueuePacket(SPRQueue *queue, SPRPacket *packet)
{
    if (!Fits(queue, packet->header.length, packet->pixelBytes))
        return false;
    if (queue->tail != NULL)
        queue->tail->next = packet;
    else
        queue->head = packet;
    queue->tail = packet;
    ++queue->count;
    queue->bytes += packet->header.length;
    queue->pixels += packet->pixelBytes;
    return true;
}

static SPRPacket *TakePacket(SPRQueue *queue)
{
    SPRPacket *p = queue->head;
    if (p != NULL) {
        queue->head = p->next;
        if (queue->head == NULL)
            queue->tail = NULL;
        p->next = NULL;
        --queue->count;
        queue->bytes -= p->header.length;
        queue->pixels -= p->pixelBytes;
    }
    return p;
}

static void SignalMain(SPRChannel *channel)
{
    CFRunLoopSourceSignal(channel->source);
    CFRunLoopWakeUp(channel->loop);
}

static void WakeWorker(SPRChannel *channel)
{
    char byte = 0;
    ssize_t result;
    do {
        result = write(channel->wake[1], &byte, 1);
    } while (result < 0 && errno == EINTR);
}

static bool SetLocalDescriptor(int fd)
{
    return fcntl(fd, F_SETFD, FD_CLOEXEC) == 0 &&
        fcntl(fd, F_SETFL, O_NONBLOCK) == 0;
}

static uint32_t NextSequence(uint32_t previous)
{
    return previous == UINT32_MAX ? 1 : previous + 1;
}

// Do not mmap a descriptor supplied by the peer. Even after fstat it
// could be truncated. pread into private memory yields a clean failure.
static bool CopyFrame(SPRChannel *channel, SPRPacket *packet)
{
    SPRReader r = SPRRead(packet->bytes + SPRHeaderSize, packet->header.length);
    SPRBacking *backing = &channel->backing[SPRReadWord(&r) - 1];
    SPRReadWord(&r);
    SPRReadWord(&r);
    SPRReadWord(&r);
    SPRReadWord(&r);
    size_t width = SPRReadWord(&r);
    size_t height = SPRReadWord(&r);
    bool replacement = SPRReadWord(&r);
    uint32_t capacity = SPRReadWord(&r);
    if (replacement != (packet->fd >= 0))
        return false;
    if (replacement) {
        struct stat st;
        if (fstat(packet->fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size != capacity)
            return false;
        if (backing->fd >= 0)
            close(backing->fd);
        backing->fd = packet->fd;
        backing->capacity = capacity;
        packet->fd = -1;
    }
    if (backing->fd < 0 || backing->capacity != capacity)
        return false;
    packet->pixelBytes = width * height * 4;
    packet->pixels = malloc(packet->pixelBytes);
    if (packet->pixels == NULL)
        return false;
    size_t copied = 0;
    while (copied < packet->pixelBytes) {
        ssize_t n = pread(backing->fd, (char *)packet->pixels + copied, packet->pixelBytes - copied, copied);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return false;
        copied += (size_t)n;
    }
    return true;
}

static bool Deliver(SPRChannel *channel, SPRPacket *packet)
{
    if (packet->header.type == SPRFrame) {
        if (!CopyFrame(channel, packet))
            return false;
    } else if (packet->fd >= 0) {
        return false;
    }
    if (packet->header.type == SPRWindowGone) {
        SPRReader r = SPRRead(packet->bytes + SPRHeaderSize, packet->header.length);
        SPRBacking *backing = &channel->backing[SPRReadWord(&r) - 1];
        if (backing->fd >= 0)
            close(backing->fd);
        backing->fd = -1;
        backing->capacity = 0;
    }

    pthread_mutex_lock(&channel->lock);
    bool merged = !channel->stopped && Coalesce(&channel->incoming, packet);
    bool ok = merged || (!channel->stopped && QueuePacket(&channel->incoming, packet));
    if (ok)
        SignalMain(channel);
    pthread_mutex_unlock(&channel->lock);
    if (merged)
        FreePacket(packet);
    return ok;
}

// Read only up to the nearest framing boundary. An fd may accompany
// precisely the first byte; recvmsg on every read also catches late fds.
static ssize_t ReceivePart(int socket, uint8_t *bytes, size_t count, bool first, int *fd)
{
    union { struct cmsghdr align; char bytes[CMSG_SPACE(sizeof(int) * 8)]; } control;
    struct iovec iov = { bytes, count };
    struct msghdr msg;
    memset(&msg, 0, sizeof(msg));
    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;
    msg.msg_control = control.bytes;
    msg.msg_controllen = sizeof(control.bytes);
    ssize_t n = recvmsg(socket, &msg, 0);
    if (n <= 0)
        return n;

    bool valid = (msg.msg_flags & (MSG_CTRUNC | MSG_TRUNC)) == 0;
    for (struct cmsghdr *c = CMSG_FIRSTHDR(&msg); c != NULL; c = CMSG_NXTHDR(&msg, c)) {
        if (c->cmsg_level != SOL_SOCKET || c->cmsg_type != SCM_RIGHTS || c->cmsg_len < CMSG_LEN(0)) {
            valid = false;
            continue;
        }
        size_t length = c->cmsg_len - CMSG_LEN(0);
        if (length != sizeof(int))
            valid = false;
        for (size_t i = 0; i + sizeof(int) <= length; i += sizeof(int)) {
            int received;
            memcpy(&received, CMSG_DATA(c) + i, sizeof(received));
            if (first && *fd < 0 && valid && SetLocalDescriptor(received))
                *fd = received;
            else {
                close(received);
                valid = false;
            }
        }
    }
    return valid ? n : 0;
}

typedef struct {
    uint8_t header[SPRHeaderSize];
    size_t offset;
    int fd;
    SPRPacket *packet;
} SPRReceiveState;

static bool Receive(SPRChannel *channel, SPRReceiveState *state)
{
    SPRPacket *packet = state->packet;
    uint8_t *bytes = packet != NULL ? packet->bytes + SPRHeaderSize : state->header;
    size_t total = packet != NULL ? packet->header.length : SPRHeaderSize;
    // A one-byte read keeps an fd on any later byte from looking like a valid attachment.
    size_t count = state->offset == 0 && packet == NULL ? 1 : total - state->offset;
    ssize_t n = ReceivePart(channel->socket, bytes + state->offset, count,
        packet == NULL && state->offset == 0, &state->fd);
    if (n < 0)
        return errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK;
    if (n == 0)
        return false;
    state->offset += (size_t)n;
    if (state->offset < total)
        return true;
    if (packet == NULL) {
        SPRHeader header;
        SPRDirection peer = channel->direction == SPRFromHost ? SPRFromHelper : SPRFromHost;
        if (!SPRReadHeader(state->header, sizeof(state->header), peer, &header) ||
            header.sequence != NextSequence(channel->received))
            return false;
        packet = state->packet = Packet(header.length);
        if (packet == NULL)
            return false;
        packet->header = header;
        state->offset = 0;
        channel->received = header.sequence;
        if (header.length != 0)
            return true;
    }
    packet->fd = state->fd;
    state->fd = -1;
    if (!SPRValidatePayload(packet->header.type, packet->bytes + SPRHeaderSize, packet->header.length) ||
        !Deliver(channel, packet))
        return false;
    state->packet = NULL;
    state->offset = 0;
    return true;
}

static ssize_t SendPart(int socket, SPRPacket *packet, size_t offset)
{
    size_t length = SPRHeaderSize + packet->header.length - offset;
    if (packet->fd < 0 || offset != 0)
        return send(socket, packet->bytes + offset, length, 0);

    union { struct cmsghdr align; char bytes[CMSG_SPACE(sizeof(int))]; } control;
    struct iovec iov = { packet->bytes, 1 };
    struct msghdr msg;
    memset(&control, 0, sizeof(control));
    memset(&msg, 0, sizeof(msg));
    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;
    msg.msg_control = control.bytes;
    msg.msg_controllen = sizeof(control.bytes);
    struct cmsghdr *c = CMSG_FIRSTHDR(&msg);
    c->cmsg_level = SOL_SOCKET;
    c->cmsg_type = SCM_RIGHTS;
    c->cmsg_len = CMSG_LEN(sizeof(int));
    memcpy(CMSG_DATA(c), &packet->fd, sizeof(int));
    return sendmsg(socket, &msg, 0);
}

static void RunChannel(SPRChannel *channel)
{
    SPRReceiveState reading = { {0}, 0, -1, NULL };
    SPRPacket *sending = NULL;
    size_t offset = 0;
    for (;;) {
        pthread_mutex_lock(&channel->lock);
        if (sending == NULL)
            sending = TakePacket(&channel->outgoing);
        bool stopped = channel->stopped;
        // While the main thread is busy the peer's messages wait in the socket.
        bool paused = channel->paused = !Fits(&channel->incoming, SPRMaxPayload, SPRMaxSharedBytes);
        pthread_mutex_unlock(&channel->lock);
        if (stopped)
            break;

        struct pollfd fds[] = {
            { channel->socket, (paused ? 0 : POLLIN) | (sending != NULL ? POLLOUT : 0), 0 },
            { channel->wake[0], POLLIN, 0 }
        };
        if (poll(fds, 2, -1) < 0) {
            if (errno == EINTR)
                continue;
            break;
        }
        if (fds[1].revents & POLLIN) {
            char buffer[128];
            (void)read(channel->wake[0], buffer, sizeof(buffer));
        }
        if (paused && (fds[0].revents & (POLLHUP | POLLERR | POLLNVAL)))
            break;
        if (fds[0].revents & (POLLIN | POLLHUP | POLLERR | POLLNVAL))
            if (!Receive(channel, &reading))
                break;
        if (fds[0].revents & POLLOUT) {
            ssize_t n = SendPart(channel->socket, sending, offset);
            if (n < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK))
                continue;
            if (n <= 0)
                break;
            offset += (size_t)n;
            if (offset == SPRHeaderSize + sending->header.length) {
                FreePacket(sending);
                sending = NULL;
                offset = 0;
            }
        }
    }
    // Exit even if a pane has stopped servicing the AppKit run loop.
    if (channel->direction == SPRFromHelper)
        _exit(0);
    shutdown(channel->socket, SHUT_RDWR);
    if (reading.fd >= 0)
        close(reading.fd);
    FreePacket(reading.packet);
    FreePacket(sending);
    pthread_mutex_lock(&channel->lock);
    channel->stopped = channel->finished = true;
    SignalMain(channel);
    pthread_mutex_unlock(&channel->lock);
}

@interface SPRemoteConnection ()
- (void)drainIncoming;
@end

static void DrainIncoming(void *context)
{
    [(SPRemoteConnection *)context drainIncoming];
}

@implementation SPRemoteConnection

- (id)initWithSocket:(int)socket direction:(SPRDirection)direction delegate:(id<SPRemoteConnectionDelegate>)delegate
{
    self = [super init];
    if (self == nil) {
        close(socket);
        return nil;
    }
    _channel = calloc(1, sizeof(*_channel));
    if (_channel == NULL || pthread_mutex_init(&_channel->lock, NULL) != 0) {
        free(_channel);
        _channel = NULL;
        close(socket);
        [self release];
        return nil;
    }
    _channel->socket = socket;
    _channel->wake[0] = _channel->wake[1] = -1;
    for (unsigned i = 0; i < SPRMaxSurface; ++i)
        _channel->backing[i].fd = -1;
    int noSignal = 1;
    if (!SetLocalDescriptor(socket) || setsockopt(socket, SOL_SOCKET, SO_NOSIGPIPE, &noSignal, sizeof(noSignal)) < 0 ||
        pipe(_channel->wake) < 0 || !SetLocalDescriptor(_channel->wake[0]) || !SetLocalDescriptor(_channel->wake[1])) {
        [self release];
        return nil;
    }

    _delegate = delegate;
    _channel->direction = direction;
    _channel->loop = CFRunLoopGetCurrent();
    CFRetain(_channel->loop);
    CFRunLoopSourceContext context = { 0, self, NULL, NULL, NULL, NULL, NULL, NULL, NULL, DrainIncoming };
    _channel->source = CFRunLoopSourceCreate(NULL, 0, &context);
    if (_channel->source == NULL) {
        [self release];
        return nil;
    }
    CFRunLoopAddSource(_channel->loop, _channel->source, (CFStringRef)NSDefaultRunLoopMode);
    CFRunLoopAddSource(_channel->loop, _channel->source, (CFStringRef)NSEventTrackingRunLoopMode);
    CFRunLoopAddSource(_channel->loop, _channel->source, (CFStringRef)NSModalPanelRunLoopMode);
    [NSThread detachNewThreadSelector:@selector(runWorker:) toTarget:self withObject:nil];
    return self;
}

- (void)runWorker:(id)unused
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    RunChannel(_channel);
    [pool drain];
}

- (void)drainIncoming
{
    [self retain];
    SPRChannel *channel = _channel;
    pthread_mutex_lock(&channel->lock);
    SPRPacket *packet = TakePacket(&channel->incoming);
    bool finished = channel->finished;
    if (channel->incoming.head != NULL || (packet != NULL && finished))
        SignalMain(channel);
    bool resume = channel->paused && Fits(&channel->incoming, SPRMaxPayload, SPRMaxSharedBytes);
    pthread_mutex_unlock(&channel->lock);
    if (resume)
        WakeWorker(channel);

    id<SPRemoteConnectionDelegate> delegate = [_delegate retain];
    @try {
        if (packet != NULL) {
            SPRReader reader = SPRRead(packet->bytes + SPRHeaderSize, packet->header.length);
            [delegate remoteConnection:self received:packet->header payload:reader pixels:packet->pixels];
        } else if (finished) {
            [self invalidate];
            [delegate remoteConnectionClosed:self];
        }
    } @finally {
        FreePacket(packet);
        [delegate release];
        [self release];
    }
}

- (uint32_t)send:(SPRType)type bytes:(const void *)payload length:(size_t)length descriptor:(int)fd
{
    SPRChannel *channel = _channel;
    uint32_t sequence = NextSequence(channel->sent);
    SPRPacket *packet = length <= SPRMaxPayload ? Packet(length) : NULL;
    bool ok = packet != NULL && SPREncodeHeader(packet->bytes, SPRHeaderSize, channel->direction,
        type, sequence, payload, length);
    if (ok) {
        packet->header.length = (uint32_t)length;
        if (fd >= 0) {
            packet->fd = fcntl(fd, F_DUPFD_CLOEXEC, 0);
            ok = packet->fd >= 0;
        }
        if (length != 0)
            memcpy(packet->bytes + SPRHeaderSize, payload, length);
    }

    pthread_mutex_lock(&channel->lock);
    bool drop = ok && (Coalesce(&channel->outgoing, packet) || (IsMotion(packet) && channel->outgoing.count >= SPRQueueMotion) ||
        (IsInput(packet) && channel->outgoing.count >= SPRQueueInput));
    if (drop) {
        FreePacket(packet);
        sequence = channel->sent;
    } else if (ok && !channel->stopped && QueuePacket(&channel->outgoing, packet)) {
        channel->sent = sequence;
    } else {
        channel->stopped = true;
        sequence = 0;
    }
    pthread_mutex_unlock(&channel->lock);
    WakeWorker(channel);
    if (sequence == 0)
        FreePacket(packet);
    return sequence;
}

- (uint32_t)send:(SPRType)type words:(const uint32_t *)words count:(size_t)count
{
    uint8_t bytes[64];
    SPRWriter writer = SPRWrite(bytes, sizeof(bytes));
    for (size_t i = 0; i < count; ++i)
        SPRWriteWord(&writer, words[i]);
    return [self send:type writer:writer buffer:bytes];
}

- (uint32_t)send:(SPRType)type writer:(SPRWriter)writer buffer:(const void *)buffer
{
    size_t length = writer.ok ? (size_t)(writer.bytes - (const uint8_t *)buffer) : SPRMaxPayload + 1;
    return [self send:type bytes:buffer length:length descriptor:-1];
}

- (void)invalidate
{
    _delegate = nil;
    if (_channel == NULL)
        return;
    if (_channel->source != NULL) CFRunLoopSourceInvalidate(_channel->source);
    pthread_mutex_lock(&_channel->lock);
    _channel->stopped = true;
    pthread_mutex_unlock(&_channel->lock);
    WakeWorker(_channel);
}

- (void)dealloc
{
    if (_channel != NULL) {
        SPRChannel *channel = _channel;
        if (channel->source != NULL) {
            CFRunLoopSourceInvalidate(channel->source);
            CFRelease(channel->source);
        }
        if (channel->loop != NULL)
            CFRelease(channel->loop);
        close(channel->socket);
        if (channel->wake[0] >= 0)
            close(channel->wake[0]);
        if (channel->wake[1] >= 0)
            close(channel->wake[1]);
        for (unsigned i = 0; i < SPRMaxSurface; ++i)
            if (channel->backing[i].fd >= 0)
                close(channel->backing[i].fd);
        SPRPacket *packet;
        while ((packet = TakePacket(&channel->incoming)) != NULL)
            FreePacket(packet);
        while ((packet = TakePacket(&channel->outgoing)) != NULL)
            FreePacket(packet);
        pthread_mutex_destroy(&channel->lock);
        free(channel);
    }
    [super dealloc];
}
@end

void SPRWriteString(SPRWriter *writer, NSString *string)
{
    NSData *utf8 = [string dataUsingEncoding:NSUTF8StringEncoding];
    SPRWriteText(writer, [utf8 bytes], [utf8 length]);
}

NSString *SPRReadString(SPRReader *reader)
{
    uint32_t length;
    const uint8_t *text = SPRReadText(reader, &length);
    if (!reader->ok || length == 0)
        return @"";
    return [[[NSString alloc] initWithBytes:text length:length encoding:NSUTF8StringEncoding] autorelease];
}
