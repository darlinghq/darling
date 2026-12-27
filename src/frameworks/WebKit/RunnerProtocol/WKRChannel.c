/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#include "WKRChannel.h"
#include <CoreFoundation/CoreFoundation.h>
#include <mach/notify.h>
#include <servers/bootstrap.h>
#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

// How long the client waits for a runner it started to say hello, and a peer for the answer to it.
// Long: a runner that exits is noticed at once, and one that is alive may only be slow to load its
// libraries from a busy disk. Giving up on it leaves the client without WebKit.
#define WKR_HANDSHAKE_TIMEOUT_MS 120000u
#define WKR_HANDSHAKE_POLL_MS 250u
// How often and how long a dead runner is waited for: its port dies shortly before the process
// can be collected.
#define WKR_REAP_TRIES 40
#define WKR_REAP_PAUSE_US 5000

typedef struct WKRQueued {
	struct WKRQueued* next;
	WKRMessage message;
} WKRQueued;

struct WKRChannel {
	mach_port_t ownPort;       // receive right
	mach_port_t peerPort;      // send right
	pid_t peerPID;
	int spawnedPeer;           // the peer is our child: reap it when it goes away

	WKRMessageHandler handler;
	WKRDisconnectHandler disconnect;
	void* context;

	pthread_t thread;
	int threadStarted;
	CFRunLoopRef mainRunLoop;
	CFRunLoopSourceRef source;

	pthread_mutex_t lock;
	pthread_cond_t cond;
	uint32_t nextSerial;       // under lock
	WKRQueued* queueHead;      // under lock: for the main run loop
	WKRQueued* queueTail;
	WKRQueued* replies;        // under lock: replies not yet claimed
	int peerDead;              // under lock
	int disconnectReported;    // main thread only
	int invalidated;           // under lock
	int busy;                  // main thread: calls on the stack that use the channel
	int destroyWanted;         // main thread: invalidated while busy, free on the way out
};

#pragma mark - Messages

void WKRMessageDispose(WKRMessage* message)
{
	if (message->port != MACH_PORT_NULL) {
		mach_port_deallocate(mach_task_self(), message->port);
		message->port = MACH_PORT_NULL;
	}
	if (message->oolAddress != NULL) {
		vm_deallocate(mach_task_self(), (vm_address_t) message->oolAddress, message->oolSize);
		message->oolAddress = NULL;
	}
	free(message->storage);
	message->storage = NULL;
}

// Takes apart a received Mach message (in storage, which the result then owns). 0 if it is not one
// of ours; storage is then freed and every right or region it carried released.
static int decodeMachMessage(void* storage, WKRMessage* out)
{
	mach_msg_header_t* header = (mach_msg_header_t*) storage;
	uint8_t* cursor = (uint8_t*) (header + 1);
	uint8_t* end = (uint8_t*) storage + header->msgh_size;
	const uint8_t* body;
	uint32_t bodyLength;

	memset(out, 0, sizeof(*out));
	out->storage = storage;
	out->msgID = (uint32_t) header->msgh_id;

	if (header->msgh_bits & MACH_MSGH_BITS_COMPLEX) {
		mach_msg_body_t* complexBody = (mach_msg_body_t*) cursor;
		mach_msg_size_t i;
		cursor = (uint8_t*) (complexBody + 1);
		for (i = 0; i < complexBody->msgh_descriptor_count; i++) {
			mach_msg_type_descriptor_t* d = (mach_msg_type_descriptor_t*) cursor;
			if (cursor + sizeof(mach_msg_type_descriptor_t) > end)
				goto bad;
			switch (d->type) {
			case MACH_MSG_PORT_DESCRIPTOR: {
				mach_msg_port_descriptor_t* pd = (mach_msg_port_descriptor_t*) cursor;
				if (out->port == MACH_PORT_NULL)
					out->port = pd->name;
				else if (pd->name != MACH_PORT_NULL)
					mach_port_deallocate(mach_task_self(), pd->name);
				cursor += sizeof(*pd);
				break;
			}
			case MACH_MSG_OOL_DESCRIPTOR: {
				mach_msg_ool_descriptor_t* od = (mach_msg_ool_descriptor_t*) cursor;
				if (out->oolAddress == NULL) {
					out->oolAddress = od->address;
					out->oolSize = od->size;
				} else if (od->address != NULL) {
					vm_deallocate(mach_task_self(), (vm_address_t) od->address, od->size);
				}
				cursor += sizeof(*od);
				break;
			}
			default:
				// no other descriptor is part of the protocol
				goto bad;
			}
		}
	}

	if (out->oolAddress != NULL) {
		body = (const uint8_t*) out->oolAddress;
		bodyLength = out->oolSize;
	} else {
		body = cursor;
		bodyLength = (cursor <= end) ? (uint32_t) (end - cursor) : 0;
	}
	WKRReaderInit(&out->body, body, bodyLength);
	if (!WKRReadHeader(&out->body, &out->header))
		goto bad;
	return 1;

bad:
	WKRMessageDispose(out);
	return 0;
}

#pragma mark - Sending

static int sendMachMessage(mach_port_t destination, uint32_t msgID, const WKRWriter* w,
	mach_port_t port, mach_msg_type_name_t disposition, mach_msg_timeout_t timeoutMS)
{
	int outOfLine = w->length > WKR_INLINE_BODY_MAX;
	mach_msg_size_t descriptors = (port != MACH_PORT_NULL ? 1 : 0) + (outOfLine ? 1 : 0);
	mach_msg_size_t size = sizeof(mach_msg_header_t);
	mach_msg_header_t* header;
	uint8_t* cursor;
	kern_return_t kr;
	mach_msg_option_t options = MACH_SEND_MSG;

	if (w->failed || destination == MACH_PORT_NULL)
		goto unsent;
	if (descriptors != 0)
		size += sizeof(mach_msg_body_t) + (port != MACH_PORT_NULL ? sizeof(mach_msg_port_descriptor_t) : 0)
			+ (outOfLine ? sizeof(mach_msg_ool_descriptor_t) : 0);
	if (!outOfLine)
		size += w->length;

	header = (mach_msg_header_t*) calloc(1, size);
	if (header == NULL)
		goto unsent;
	header->msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0) | (descriptors ? MACH_MSGH_BITS_COMPLEX : 0);
	header->msgh_size = size;
	header->msgh_remote_port = destination;
	header->msgh_local_port = MACH_PORT_NULL;
	header->msgh_id = (mach_msg_id_t) msgID;
	cursor = (uint8_t*) (header + 1);

	if (descriptors != 0) {
		mach_msg_body_t* body = (mach_msg_body_t*) cursor;
		body->msgh_descriptor_count = descriptors;
		cursor = (uint8_t*) (body + 1);
		if (port != MACH_PORT_NULL) {
			mach_msg_port_descriptor_t* pd = (mach_msg_port_descriptor_t*) cursor;
			pd->name = port;
			pd->disposition = disposition;
			pd->type = MACH_MSG_PORT_DESCRIPTOR;
			cursor += sizeof(*pd);
		}
		if (outOfLine) {
			mach_msg_ool_descriptor_t* od = (mach_msg_ool_descriptor_t*) cursor;
			od->address = w->bytes;
			od->size = w->length;
			od->deallocate = FALSE;
			od->copy = MACH_MSG_VIRTUAL_COPY;
			od->type = MACH_MSG_OOL_DESCRIPTOR;
			cursor += sizeof(*od);
		}
	}
	if (!outOfLine && w->length != 0)
		memcpy(cursor, w->bytes, w->length);

	if (timeoutMS != 0)
		options |= MACH_SEND_TIMEOUT;
	kr = mach_msg(header, options, size, 0, MACH_PORT_NULL, timeoutMS, MACH_PORT_NULL);
	if (kr != MACH_MSG_SUCCESS && port != MACH_PORT_NULL && disposition == MACH_MSG_TYPE_MOVE_SEND) {
		// The right that was to move is still ours. (The out-of-line memory is the writer's.)
		mach_port_deallocate(mach_task_self(), port);
	}
	free(header);
	return kr == MACH_MSG_SUCCESS ? 0 : -1;

unsent:
	if (port != MACH_PORT_NULL && disposition == MACH_MSG_TYPE_MOVE_SEND)
		mach_port_deallocate(mach_task_self(), port);
	return -1;
}

uint32_t WKRChannelBeginMessage(WKRChannel* channel, WKRWriter* w, uint32_t viewID, uint32_t flags)
{
	uint32_t serial;
	pthread_mutex_lock(&channel->lock);
	serial = channel->nextSerial++;
	if (channel->nextSerial == 0)
		channel->nextSerial = 1;
	pthread_mutex_unlock(&channel->lock);
	WKRWriterInit(w);
	WKRWriteHeader(w, serial, 0, viewID, flags);
	return serial;
}

void WKRChannelBeginReply(WKRChannel* channel, WKRWriter* w, const WKRMessage* request, int32_t status)
{
	uint32_t serial;
	pthread_mutex_lock(&channel->lock);
	serial = channel->nextSerial++;
	if (channel->nextSerial == 0)
		channel->nextSerial = 1;
	pthread_mutex_unlock(&channel->lock);
	WKRWriterInit(w);
	WKRWriteHeader(w, serial, request->header.serial, request->header.viewID, 0);
	WKRWriteI32(w, status);
}

int WKRChannelSend(WKRChannel* channel, uint32_t msgID, WKRWriter* w, mach_port_t port, mach_msg_type_name_t disposition)
{
	int result = sendMachMessage(channel->peerPort, msgID, w, port, disposition, 0);
	WKRWriterFree(w);
	return result;
}

void WKRChannelReplyStatus(WKRChannel* channel, const WKRMessage* request, int32_t status)
{
	WKRWriter w;
	if (!(request->header.flags & WKR_FLAG_WANTS_REPLY))
		return;
	WKRChannelBeginReply(channel, &w, request, status);
	WKRChannelSend(channel, WKR_MSG_REPLY, &w, MACH_PORT_NULL, 0);
}

#pragma mark - Receiving

static void enqueue(WKRQueued** head, WKRQueued** tail, WKRQueued* item)
{
	item->next = NULL;
	if (*tail != NULL)
		(*tail)->next = item;
	else
		*head = item;
	*tail = item;
}

// Receives one message on port into a malloc'ed buffer. MACH_RCV_TIMED_OUT and the like are returned as is.
static kern_return_t receiveMachMessage(mach_port_t port, mach_msg_timeout_t timeoutMS, void** storageOut)
{
	mach_msg_size_t capacity = 4096;
	void* storage = NULL;
	kern_return_t kr;
	for (;;) {
		mach_msg_option_t options = MACH_RCV_MSG | MACH_RCV_LARGE
			| MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT);
		void* grown = realloc(storage, capacity + MAX_TRAILER_SIZE);
		if (grown == NULL) {
			free(storage);
			return KERN_RESOURCE_SHORTAGE;
		}
		storage = grown;
		if (timeoutMS != MACH_MSG_TIMEOUT_NONE)
			options |= MACH_RCV_TIMEOUT;
		kr = mach_msg((mach_msg_header_t*) storage, options, 0, capacity + MAX_TRAILER_SIZE, port, timeoutMS, MACH_PORT_NULL);
		if (kr == MACH_RCV_TOO_LARGE) {
			// with MACH_RCV_LARGE the message stays queued and msgh_size says how large it is
			mach_msg_size_t needed = ((mach_msg_header_t*) storage)->msgh_size;
			if (needed > WKR_INLINE_BODY_MAX + 4096u) {
				// larger than the protocol allows inline: take it off the queue and drop it
				kr = mach_msg((mach_msg_header_t*) storage, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, 0, port, 0, MACH_PORT_NULL);
				continue;
			}
			capacity = needed;
			continue;
		}
		if (kr != MACH_MSG_SUCCESS) {
			free(storage);
			return kr;
		}
		*storageOut = storage;
		return kr;
	}
}

// The process that sent a received message, from the audit trailer the kernel appended; -1 without
// one. The sender cannot forge it.
static pid_t senderPID(const void* storage)
{
	const mach_msg_header_t* header = (const mach_msg_header_t*) storage;
	const mach_msg_audit_trailer_t* trailer =
		(const mach_msg_audit_trailer_t*) ((const uint8_t*) storage + round_msg(header->msgh_size));
	if (trailer->msgh_trailer_type != MACH_MSG_TRAILER_FORMAT_0 || trailer->msgh_trailer_size < sizeof(*trailer))
		return -1;
	// the process ID of an audit token (audit_token_to_pid of libbsm, which this does not link)
	return (pid_t) trailer->msgh_audit.val[5];
}

static void markPeerDead(WKRChannel* channel)
{
	pthread_mutex_lock(&channel->lock);
	channel->peerDead = 1;
	pthread_cond_broadcast(&channel->cond);
	pthread_mutex_unlock(&channel->lock);
	if (channel->source != NULL) {
		CFRunLoopSourceSignal(channel->source);
		CFRunLoopWakeUp(channel->mainRunLoop);
	}
}

static void* receiveThread(void* arg)
{
	WKRChannel* channel = (WKRChannel*) arg;
	for (;;) {
		void* storage = NULL;
		WKRQueued* item;
		mach_msg_header_t* header;
		kern_return_t kr = receiveMachMessage(channel->ownPort, MACH_MSG_TIMEOUT_NONE, &storage);
		if (kr != MACH_MSG_SUCCESS) {
			// the receive right was destroyed by WKRChannelInvalidate, or receiving is broken
			markPeerDead(channel);
			break;
		}
		header = (mach_msg_header_t*) storage;
		if (header->msgh_id == MACH_NOTIFY_DEAD_NAME) {
			// a notification from the kernel: our send right to the peer is a dead name now
			mach_dead_name_notification_t* n = (mach_dead_name_notification_t*) storage;
			mach_port_t dead = n->not_port;
			free(storage);
			// the notification carries a reference to the dead name; channelDestroy drops the channel's own
			mach_port_deallocate(mach_task_self(), dead);
			if (dead == channel->peerPort) {
				markPeerDead(channel);
				break;
			}
			continue;
		}
		if (header->msgh_id == MACH_NOTIFY_SEND_ONCE || header->msgh_id == MACH_NOTIFY_PORT_DELETED) {
			free(storage);
			continue;
		}

		item = (WKRQueued*) calloc(1, sizeof(*item));
		if (item == NULL) {
			mach_msg_destroy(header);
			free(storage);
			continue;
		}
		if (!decodeMachMessage(storage, &item->message)) {
			free(item);
			continue;
		}

		pthread_mutex_lock(&channel->lock);
		if (item->message.msgID == WKR_MSG_REPLY && item->message.header.replyTo != 0) {
			item->next = channel->replies;
			channel->replies = item;
		} else {
			enqueue(&channel->queueHead, &channel->queueTail, item);
		}
		pthread_cond_broadcast(&channel->cond);
		pthread_mutex_unlock(&channel->lock);
		CFRunLoopSourceSignal(channel->source);
		CFRunLoopWakeUp(channel->mainRunLoop);
	}
	return NULL;
}

static void handleQueued(WKRChannel* channel, WKRQueued* item)
{
	if (channel->handler != NULL)
		channel->handler(channel, &item->message, channel->context);
	WKRMessageDispose(&item->message);
	free(item);
}

static void channelDestroy(WKRChannel* channel);

// A handler may invalidate the channel while a function of the channel that called it is still
// running (the disconnect handler always does, and a handler may run the run loop): the memory
// goes when the last of them returns.
static void channelLeave(WKRChannel* channel)
{
	if (--channel->busy == 0 && channel->destroyWanted)
		channelDestroy(channel);
}

static void reportDisconnectIfNeeded(WKRChannel* channel)
{
	int dead;
	pthread_mutex_lock(&channel->lock);
	dead = channel->peerDead && !channel->invalidated;
	pthread_mutex_unlock(&channel->lock);
	if (dead && !channel->disconnectReported) {
		channel->disconnectReported = 1;
		if (channel->spawnedPeer && channel->peerPID > 0) {
			// our child: collect it (the application may have done that already)
			int status;
			int tries;
			for (tries = 0; tries < WKR_REAP_TRIES; tries++) {
				pid_t got = waitpid(channel->peerPID, &status, WNOHANG);
				if (got == channel->peerPID || (got < 0 && errno != EINTR))
					break;
				usleep(WKR_REAP_PAUSE_US);
			}
		}
		if (channel->disconnect != NULL)
			channel->disconnect(channel, channel->context);
	}
}

// The main run loop source: hands the queued messages to the handler, in order.
static void performSource(void* info)
{
	WKRChannel* channel = (WKRChannel*) info;
	channel->busy++;
	for (;;) {
		WKRQueued* item;
		pthread_mutex_lock(&channel->lock);
		item = channel->invalidated ? NULL : channel->queueHead;
		if (item != NULL) {
			channel->queueHead = item->next;
			if (channel->queueHead == NULL)
				channel->queueTail = NULL;
		}
		pthread_mutex_unlock(&channel->lock);
		if (item == NULL)
			break;
		handleQueued(channel, item);
	}
	reportDisconnectIfNeeded(channel);
	channelLeave(channel);
}

int WKRChannelSendSync(WKRChannel* channel, uint32_t msgID, WKRWriter* w, mach_port_t port, mach_msg_type_name_t disposition,
	uint32_t serial, unsigned timeoutMS, WKRMessage* reply)
{
	struct timeval now;
	struct timespec deadline;
	int result = -1;

	memset(reply, 0, sizeof(*reply));
	if (sendMachMessage(channel->peerPort, msgID, w, port, disposition, 0) != 0) {
		WKRWriterFree(w);
		return -1;
	}
	WKRWriterFree(w);

	gettimeofday(&now, NULL);
	deadline.tv_sec = now.tv_sec + timeoutMS / 1000u;
	deadline.tv_nsec = (long) now.tv_usec * 1000L + (long) (timeoutMS % 1000u) * 1000000L;
	if (deadline.tv_nsec >= 1000000000L) {
		deadline.tv_sec++;
		deadline.tv_nsec -= 1000000000L;
	}

	channel->busy++;
	pthread_mutex_lock(&channel->lock);
	for (;;) {
		WKRQueued** link;
		WKRQueued* request = NULL;
		WKRQueued* previous = NULL;
		WKRQueued* cursor;

		for (link = &channel->replies; *link != NULL; link = &(*link)->next) {
			if ((*link)->message.header.replyTo == serial) {
				WKRQueued* found = *link;
				*link = found->next;
				*reply = found->message;
				free(found);
				result = 0;
				break;
			}
		}
		if (result == 0 || channel->peerDead || channel->invalidated)
			break;

		// the peer's own synchronous requests are answered while we wait
		for (cursor = channel->queueHead; cursor != NULL; previous = cursor, cursor = cursor->next) {
			if (cursor->message.header.flags & WKR_FLAG_WANTS_REPLY) {
				request = cursor;
				if (previous != NULL)
					previous->next = cursor->next;
				else
					channel->queueHead = cursor->next;
				if (channel->queueTail == cursor)
					channel->queueTail = previous;
				break;
			}
		}
		if (request != NULL) {
			pthread_mutex_unlock(&channel->lock);
			handleQueued(channel, request);
			pthread_mutex_lock(&channel->lock);
			continue;
		}

		if (pthread_cond_timedwait(&channel->cond, &channel->lock, &deadline) == ETIMEDOUT)
			break;
	}
	pthread_mutex_unlock(&channel->lock);
	channelLeave(channel);
	return result;
}

#pragma mark - Setting up

static WKRChannel* channelCreate(WKRMessageHandler handler, WKRDisconnectHandler disconnect, void* context)
{
	WKRChannel* channel = (WKRChannel*) calloc(1, sizeof(*channel));
	if (channel == NULL)
		return NULL;
	channel->handler = handler;
	channel->disconnect = disconnect;
	channel->context = context;
	channel->nextSerial = 1;
	channel->ownPort = MACH_PORT_NULL;
	channel->peerPort = MACH_PORT_NULL;
	pthread_mutex_init(&channel->lock, NULL);
	pthread_cond_init(&channel->cond, NULL);
	return channel;
}

static void channelDestroy(WKRChannel* channel)
{
	WKRQueued* item;
	while ((item = channel->queueHead) != NULL) {
		channel->queueHead = item->next;
		WKRMessageDispose(&item->message);
		free(item);
	}
	while ((item = channel->replies) != NULL) {
		channel->replies = item->next;
		WKRMessageDispose(&item->message);
		free(item);
	}
	if (channel->peerPort != MACH_PORT_NULL)
		mach_port_deallocate(mach_task_self(), channel->peerPort);
	if (channel->ownPort != MACH_PORT_NULL)
		mach_port_mod_refs(mach_task_self(), channel->ownPort, MACH_PORT_RIGHT_RECEIVE, -1);
	pthread_mutex_destroy(&channel->lock);
	pthread_cond_destroy(&channel->cond);
	free(channel);
}

// Once both ports are known: watch the peer's port and start receiving.
static int channelStart(WKRChannel* channel)
{
	mach_port_t previous = MACH_PORT_NULL;
	CFRunLoopSourceContext sourceContext;
	kern_return_t kr = mach_port_request_notification(mach_task_self(), channel->peerPort, MACH_NOTIFY_DEAD_NAME, 0,
		channel->ownPort, MACH_MSG_TYPE_MAKE_SEND_ONCE, &previous);
	if (kr != KERN_SUCCESS)
		return -1;
	if (previous != MACH_PORT_NULL)
		mach_port_deallocate(mach_task_self(), previous);

	memset(&sourceContext, 0, sizeof(sourceContext));
	sourceContext.info = channel;
	sourceContext.perform = performSource;
	channel->mainRunLoop = CFRunLoopGetMain();
	channel->source = CFRunLoopSourceCreate(kCFAllocatorDefault, 0, &sourceContext);
	if (channel->source == NULL)
		return -1;
	CFRunLoopAddSource(channel->mainRunLoop, channel->source, kCFRunLoopCommonModes);

	if (pthread_create(&channel->thread, NULL, receiveThread, channel) != 0)
		return -1;
	channel->threadStarted = 1;
	return 0;
}

static mach_port_t allocateReceivePort(void)
{
	mach_port_t port = MACH_PORT_NULL;
	if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port) != KERN_SUCCESS)
		return MACH_PORT_NULL;
	return port;
}

// The CPU type of this slice, for the hello messages (diagnostics only).
static uint32_t ownCPUType(void)
{
#if defined(__x86_64__)
	return CPU_TYPE_X86_64;
#elif defined(__i386__)
	return CPU_TYPE_I386;
#elif defined(__arm64__) || defined(__aarch64__)
	return CPU_TYPE_ARM64;
#elif defined(__ppc__)
	return CPU_TYPE_POWERPC;
#else
	return 0;
#endif
}

// The client's bundle, for the runner to act with its identity (see WKR_MSG_HELLO_ACK).
static void writeMainBundlePath(WKRWriter* w)
{
	char path[PATH_MAX];
	CFBundleRef bundle = CFBundleGetMainBundle();
	CFURLRef url = bundle ? CFBundleCopyBundleURL(bundle) : NULL;
	int ok = url != NULL && CFURLGetFileSystemRepresentation(url, true, (UInt8*) path, sizeof(path));
	if (url != NULL)
		CFRelease(url);
	WKRWriteCString(w, ok ? path : NULL);
}

static int isBigEndian(void)
{
	const uint16_t probe = 1;
	return *(const uint8_t*) &probe == 0;
}

WKRChannel* WKRChannelSpawnRunner(const char* path, WKRMessageHandler handler, WKRDisconnectHandler disconnect, void* context)
{
	static uint32_t counter;
	char name[128];
	mach_port_t checkin = MACH_PORT_NULL;
	char* argv[4];
	pid_t pid = -1;
	struct timeval started;
	WKRChannel* channel;
	WKRMessage hello;
	WKRWriter w;
	int helloReceived = 0;

	if (access(path, X_OK) != 0)
		return NULL;
	channel = channelCreate(handler, disconnect, context);
	if (channel == NULL)
		return NULL;

	snprintf(name, sizeof(name), "%s.%d.%u", WKR_CHECKIN_NAME_PREFIX, (int) getpid(), ++counter);
	if (bootstrap_check_in(bootstrap_port, name, &checkin) != KERN_SUCCESS)
		goto fail;

	argv[0] = "WebKitRunner";
	argv[1] = WKR_RUNNER_CHECKIN_ARG;
	argv[2] = name;
	argv[3] = NULL;
	if (posix_spawn(&pid, path, NULL, NULL, argv, environ) != 0) {
		pid = -1;
		goto fail;
	}
	channel->peerPID = pid;
	channel->spawnedPeer = 1;

	// Wait for the runner's hello, noticing a runner that exits instead. The bootstrap name can be
	// guessed: a hello from any process but the one started here is dropped.
	gettimeofday(&started, NULL);
	for (;;) {
		void* storage = NULL;
		int status;
		struct timeval now;
		kern_return_t kr = receiveMachMessage(checkin, WKR_HANDSHAKE_POLL_MS, &storage);
		if (kr == MACH_MSG_SUCCESS) {
			pid_t sender = senderPID(storage);
			if (decodeMachMessage(storage, &hello)) {
				if (sender == pid && hello.msgID == WKR_MSG_HELLO && hello.port != MACH_PORT_NULL) {
					helloReceived = 1;
					break;
				}
				WKRMessageDispose(&hello);
			}
		} else if (kr != MACH_RCV_TIMED_OUT) {
			break;
		}
		if (waitpid(pid, &status, WNOHANG) == pid) {
			pid = -1;
			break;
		}
		gettimeofday(&now, NULL);
		if ((now.tv_sec - started.tv_sec) * 1000L + (now.tv_usec - started.tv_usec) / 1000L
			>= (long) WKR_HANDSHAKE_TIMEOUT_MS)
			break;
	}
	if (!helloReceived)
		goto fail;

	channel->peerPort = hello.port;
	hello.port = MACH_PORT_NULL;
	WKRMessageDispose(&hello);

	channel->ownPort = allocateReceivePort();
	if (channel->ownPort == MACH_PORT_NULL)
		goto fail;

	WKRChannelBeginMessage(channel, &w, 0, 0);
	WKRWriteU32(&w, (uint32_t) getpid());
	WKRWriteU32(&w, ownCPUType());
	WKRWriteU32(&w, (uint32_t) isBigEndian());
	writeMainBundlePath(&w);
	if (WKRChannelSend(channel, WKR_MSG_HELLO_ACK, &w, channel->ownPort, MACH_MSG_TYPE_MAKE_SEND) != 0)
		goto fail;

	// the bootstrap name is not needed any more
	mach_port_mod_refs(mach_task_self(), checkin, MACH_PORT_RIGHT_RECEIVE, -1);
	checkin = MACH_PORT_NULL;

	if (channelStart(channel) != 0)
		goto fail;
	return channel;

fail:
	if (checkin != MACH_PORT_NULL)
		mach_port_mod_refs(mach_task_self(), checkin, MACH_PORT_RIGHT_RECEIVE, -1);
	if (pid > 0) {
		int status;
		kill(pid, SIGKILL);
		while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
			;
	}
	if (channel->threadStarted) {
		WKRChannelInvalidate(channel);
		return NULL;
	}
	if (channel->source != NULL) {
		CFRunLoopSourceInvalidate(channel->source);
		CFRelease(channel->source);
	}
	channelDestroy(channel);
	return NULL;
}

WKRChannel* WKRChannelConnectToClient(const char* checkinName, WKRMessageHandler handler, WKRDisconnectHandler disconnect, void* context)
{
	mach_port_t checkin = MACH_PORT_NULL;
	WKRChannel* channel = channelCreate(handler, disconnect, context);
	WKRWriter w;
	void* storage = NULL;
	WKRMessage ack;

	if (channel == NULL)
		return NULL;
	if (bootstrap_look_up(bootstrap_port, checkinName, &checkin) != KERN_SUCCESS)
		goto fail;
	channel->peerPort = checkin;
	channel->ownPort = allocateReceivePort();
	if (channel->ownPort == MACH_PORT_NULL)
		goto fail;

	WKRChannelBeginMessage(channel, &w, 0, 0);
	WKRWriteU32(&w, (uint32_t) getpid());
	WKRWriteU32(&w, ownCPUType());
	if (WKRChannelSend(channel, WKR_MSG_HELLO, &w, channel->ownPort, MACH_MSG_TYPE_MAKE_SEND) != 0)
		goto fail;

	// The client's answer carries its port; the checked-in one goes away.
	if (receiveMachMessage(channel->ownPort, WKR_HANDSHAKE_TIMEOUT_MS, &storage) != MACH_MSG_SUCCESS)
		goto fail;
	if (!decodeMachMessage(storage, &ack))
		goto fail;
	if (ack.msgID != WKR_MSG_HELLO_ACK || ack.port == MACH_PORT_NULL) {
		WKRMessageDispose(&ack);
		goto fail;
	}
	channel->peerPID = (pid_t) WKRReadU32(&ack.body);
	mach_port_deallocate(mach_task_self(), checkin);
	channel->peerPort = ack.port;
	ack.port = MACH_PORT_NULL;
	WKRMessageDispose(&ack);

	if (channelStart(channel) != 0)
		goto fail;
	return channel;

fail:
	if (channel->threadStarted) {
		WKRChannelInvalidate(channel);
		return NULL;
	}
	if (channel->source != NULL) {
		CFRunLoopSourceInvalidate(channel->source);
		CFRelease(channel->source);
	}
	channelDestroy(channel);
	return NULL;
}

pid_t WKRChannelPeerPID(WKRChannel* channel)
{
	return channel->peerPID;
}

int WKRChannelIsConnected(WKRChannel* channel)
{
	int connected;
	pthread_mutex_lock(&channel->lock);
	connected = !channel->peerDead && !channel->invalidated;
	pthread_mutex_unlock(&channel->lock);
	return connected;
}

void WKRChannelInvalidate(WKRChannel* channel)
{
	mach_port_t ownPort;
	pthread_mutex_lock(&channel->lock);
	channel->invalidated = 1;
	pthread_cond_broadcast(&channel->cond);
	pthread_mutex_unlock(&channel->lock);

	// Destroying the receive right ends the receiving thread's mach_msg.
	ownPort = channel->ownPort;
	channel->ownPort = MACH_PORT_NULL;
	if (ownPort != MACH_PORT_NULL)
		mach_port_mod_refs(mach_task_self(), ownPort, MACH_PORT_RIGHT_RECEIVE, -1);
	if (channel->threadStarted)
		pthread_join(channel->thread, NULL);
	if (channel->source != NULL) {
		CFRunLoopSourceInvalidate(channel->source);
		CFRelease(channel->source);
		channel->source = NULL;
	}
	channel->threadStarted = 0;
	if (channel->busy != 0)
		channel->destroyWanted = 1;
	else
		channelDestroy(channel);
}
