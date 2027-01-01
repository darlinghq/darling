/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

#include <mach/mach.h>
#include <servers/bootstrap.h>
#include <stdlib.h>
#include "DAServer.h"

#include <DiskArbitration/DADissenter.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <xpc/xpc.h>

#include "../DAProtocol.h"
#include "DAOperations.h"

static dispatch_queue_t g_queue;

// The connections that said hello, which get every event.
static xpc_connection_t* g_subscribers;
static size_t g_subscriberCount;

// State is confined to the daemon queue, like subscriptions and the disk model.
static bool g_idle = true;
static bool g_idleCheckPending;
static size_t g_activeOperations;

static void setIdle(bool idle)
{
	if (g_idle == idle)
		return;
	g_idle = idle;
	if (g_subscriberCount == 0)
		return;

	xpc_object_t event = xpc_dictionary_create(NULL, NULL, 0);
	xpc_dictionary_set_string(event, DA_KEY_EVENT, idle ? DA_EVENT_IDLE : DA_EVENT_BUSY);
	for (size_t i = 0; i < g_subscriberCount; ++i)
		xpc_connection_send_message(g_subscribers[i], event);
	xpc_release(event);
}

static void checkIdleAfterBatch(void)
{
	if (g_idleCheckPending || g_activeOperations != 0)
		return;
	g_idleCheckPending = true;
	dispatch_async(g_queue, ^{
		g_idleCheckPending = false;
		if (g_activeOperations == 0)
			setIdle(true);
	});
}

void DAServerOperationComplete(void)
{
	--g_activeOperations;
	checkIdleAfterBatch();
}

dispatch_queue_t DAServerQueue(void)
{
	return g_queue;
}

void DAServerForEachSubscriber(void (^block)(xpc_connection_t peer))
{
	for (size_t i = 0; i < g_subscriberCount; i++)
		block(g_subscribers[i]);
}

bool DAServerSetDescription(xpc_object_t message, CFDictionaryRef description)
{
	CFDataRef data = CFPropertyListCreateData(NULL, description, kCFPropertyListBinaryFormat_v1_0, 0, NULL);
	if (data == NULL)
		return false;
	xpc_dictionary_set_data(message, DA_KEY_DESCRIPTION, CFDataGetBytePtr(data), CFDataGetLength(data));
	CFRelease(data);
	return true;
}

static void broadcast(const char* event, const char* name, CFArrayRef keys, CFDictionaryRef description)
{
	if (g_queue == NULL)
		return; // the initial model scan precedes listener startup
	setIdle(false);
	checkIdleAfterBatch();
	if (g_subscriberCount == 0)
		return;

	xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);
	xpc_dictionary_set_string(message, DA_KEY_EVENT, event);
	xpc_dictionary_set_string(message, DA_KEY_NAME, name);
	DAServerSetDescription(message, description);
	if (keys != NULL)
	{
		xpc_object_t array = xpc_array_create(NULL, 0);
		for (CFIndex i = 0; i < CFArrayGetCount(keys); i++)
		{
			char key[256];
			if (CFStringGetCString(CFArrayGetValueAtIndex(keys, i), key, sizeof(key), kCFStringEncodingUTF8))
				xpc_array_set_string(array, XPC_ARRAY_APPEND, key);
		}
		xpc_dictionary_set_value(message, DA_KEY_KEYS, array);
		xpc_release(array);
	}

	for (size_t i = 0; i < g_subscriberCount; i++)
		xpc_connection_send_message(g_subscribers[i], message);
	xpc_release(message);
}

static void appeared(void* context, const char* name, CFDictionaryRef description)
{
	broadcast(DA_EVENT_APPEARED, name, NULL, description);
}

static void disappeared(void* context, const char* name, CFDictionaryRef description)
{
	broadcast(DA_EVENT_DISAPPEARED, name, NULL, description);
}

static void changed(void* context, const char* name, CFArrayRef keys, CFDictionaryRef description)
{
	broadcast(DA_EVENT_CHANGED, name, keys, description);
}

static const DAModelEvents g_events = {
	.appeared = appeared,
	.disappeared = disappeared,
	.changed = changed,
};

const DAModelEvents* DAServerEvents(void)
{
	return &g_events;
}

static void subscribe(xpc_connection_t peer)
{
	for (size_t i = 0; i < g_subscriberCount; i++)
	{
		if (g_subscribers[i] == peer)
			return;
	}
	xpc_connection_t* grown = realloc(g_subscribers, sizeof(*grown) * (g_subscriberCount + 1));
	if (grown == NULL)
		return;
	g_subscribers = grown;
	g_subscribers[g_subscriberCount++] = xpc_retain(peer);
}

static void unsubscribe(xpc_connection_t peer)
{
	for (size_t i = 0; i < g_subscriberCount; i++)
	{
		if (g_subscribers[i] == peer)
		{
			xpc_release(peer);
			g_subscribers[i] = g_subscribers[--g_subscriberCount];
			return;
		}
	}
}

static void replyStatus(xpc_object_t reply, DAReturn status)
{
	xpc_dictionary_set_int64(reply, DA_KEY_STATUS, status);
}

static void handleDescribe(xpc_object_t message, xpc_object_t reply)
{
	const char* name = xpc_dictionary_get_string(message, DA_KEY_NAME);
	bool whole;
	DAMedia* media;

	if (name == NULL)
	{
		replyStatus(reply, kDAReturnBadArgument);
		return;
	}

	media = DAModelFindName(name, &whole);
	if (media == NULL)
	{
		// the disk may belong to a volume mounted since the last rescan
		DAModelRescan(DAServerEvents());
		media = DAModelFindName(name, &whole);
	}
	if (media == NULL)
	{
		replyStatus(reply, kDAReturnNotFound);
		return;
	}

	if (!DAServerSetDescription(reply, whole ? media->whole : media->leaf))
		replyStatus(reply, kDAReturnError);
}

static void appendDisk(xpc_object_t disks, const DAMedia* media, bool whole)
{
	char name[32];
	xpc_object_t disk = xpc_dictionary_create(NULL, NULL, 0);

	DAModelName(media, whole, name, sizeof(name));
	xpc_dictionary_set_string(disk, DA_KEY_NAME, name);
	if (DAServerSetDescription(disk, whole ? media->whole : media->leaf))
		xpc_array_append_value(disks, disk);
	xpc_release(disk);
}

// The peer gets every event from now on; the reply lists the disks there are now.
static void handleHello(xpc_connection_t peer, xpc_object_t reply)
{
	xpc_object_t disks = xpc_array_create(NULL, 0);

	subscribe(peer);
	for (DAMedia* media = DAModelFirst(); media != NULL; media = media->next)
	{
		appendDisk(disks, media, false);
		appendDisk(disks, media, true);
	}
	xpc_dictionary_set_value(reply, DA_KEY_DISKS, disks);
	xpc_dictionary_set_bool(reply, DA_KEY_IDLE, g_idle);
	xpc_release(disks);
}

static void handleLookupPath(xpc_object_t message, xpc_object_t reply)
{
	const char* path = xpc_dictionary_get_string(message, DA_KEY_PATH);
	DAMedia* media;
	char name[32];

	if (path == NULL)
	{
		replyStatus(reply, kDAReturnBadArgument);
		return;
	}

	media = DAModelFindMountPoint(path);
	if (media == NULL)
	{
		DAModelRescan(DAServerEvents());
		media = DAModelFindMountPoint(path);
	}
	if (media == NULL)
	{
		replyStatus(reply, kDAReturnNotFound);
		return;
	}

	DAModelName(media, false, name, sizeof(name));
	xpc_dictionary_set_string(reply, DA_KEY_NAME, name);
}

static void handleAttachImage(xpc_connection_t peer, xpc_object_t message, xpc_object_t reply)
{
	const uint64_t blockSize = xpc_dictionary_get_uint64(message, DA_KEY_VOLUME_BLOCK);
	if (blockSize > UINT32_MAX)
	{
		xpc_dictionary_set_int64(reply, DA_KEY_ERRNO, EINVAL);
		return;
	}
	int fd = xpc_dictionary_dup_fd(message, DA_KEY_IMAGE_FD);
	const uid_t owner = xpc_connection_get_euid(peer);
	DAMedia* media;
	int error = DAModelAttachImage(fd, owner, xpc_dictionary_get_string(message, DA_KEY_IMAGE_KIND),
		xpc_dictionary_get_string(message, DA_KEY_IMAGE_SCHEME), xpc_dictionary_get_string(message, DA_KEY_VOLUME_NAME),
		xpc_dictionary_get_uint64(message, DA_KEY_VOLUME_SIZE),
		(uint32_t) blockSize, DAServerEvents(), &media);
	if (fd >= 0)
		close(fd);
	xpc_dictionary_set_int64(reply, DA_KEY_ERRNO, error);
	if (error == 0)
	{
		char name[32];
		DAModelName(media, true, name, sizeof(name));
		xpc_dictionary_set_string(reply, DA_KEY_NAME, name);
	}
}

static bool copyImagePath(const DAMedia* media, uid_t requester, char path[MAXPATHLEN])
{
	if (media == NULL || media->root || (requester != 0 && requester != media->owner))
		return false;
	if (media->imageFD >= 0)
		return fcntl(media->imageFD, F_GETPATH, path) == 0;
	strlcpy(path, media->source, MAXPATHLEN);
	return true;
}

static void handleImageSource(xpc_connection_t peer, xpc_object_t message, xpc_object_t reply)
{
	const char* name = xpc_dictionary_get_string(message, DA_KEY_NAME);
	bool whole;
	DAMedia* media = name != NULL ? DAModelFindName(name, &whole) : NULL;
	char path[MAXPATHLEN];
	if (copyImagePath(media, xpc_connection_get_euid(peer), path))
		xpc_dictionary_set_string(reply, DA_KEY_PATH, path);
}

static void handleImageList(xpc_connection_t peer, xpc_object_t reply)
{
	xpc_object_t images = xpc_array_create(NULL, 0);
	if (images == NULL)
		return;
	uid_t requester = xpc_connection_get_euid(peer);
	DAModelRescan(DAServerEvents());
	for (const DAMedia* media = DAModelFirst(); media != NULL; media = media->next)
	{
		char path[MAXPATHLEN];
		if (!copyImagePath(media, requester, path))
			continue;
		xpc_object_t image = xpc_dictionary_create(NULL, NULL, 0);
		if (image == NULL)
		{
			xpc_release(images);
			return;
		}
		char name[32];
		DAModelName(media, false, name, sizeof(name));
		xpc_dictionary_set_string(image, DA_KEY_NAME, name);
		xpc_dictionary_set_string(image, DA_KEY_PATH, path);
		xpc_array_append_value(images, image);
		xpc_release(image);
	}
	xpc_dictionary_set_value(reply, DA_KEY_IMAGES, images);
	xpc_release(images);
}

static void handleImageDescriptor(xpc_connection_t peer, xpc_object_t message, xpc_object_t reply)
{
	const char* name = xpc_dictionary_get_string(message, DA_KEY_NAME);
	bool whole;
	DAMedia* media = name != NULL ? DAModelFindName(name, &whole) : NULL;
	const uid_t requester = xpc_connection_get_euid(peer);
	int error = 0;
	if (media == NULL || whole || media->imageFD < 0)
		error = ENOENT;
	else if (requester != 0 && requester != media->owner)
		error = EACCES;
	else
		xpc_dictionary_set_fd(reply, DA_KEY_IMAGE_FD, media->imageFD);
	xpc_dictionary_set_int64(reply, DA_KEY_ERRNO, error);
}

static void appendImageEntity(xpc_object_t entities, const DAMedia* media, bool whole)
{
	CFDictionaryRef description = whole ? media->whole : media->leaf;
	CFStringRef content = CFDictionaryGetValue(description, CFSTR("DAMediaContent"));
	char name[32], contentType[64] = "";
	if (content != NULL && !CFStringGetCString(content, contentType, sizeof(contentType), kCFStringEncodingUTF8))
		return;

	DAModelName(media, whole, name, sizeof(name));
	xpc_object_t entity = xpc_dictionary_create(NULL, NULL, 0);
	if (entity == NULL)
		return;
	xpc_dictionary_set_string(entity, DA_KEY_NAME, name);
	xpc_dictionary_set_string(entity, DA_KEY_CONTENT, contentType);
	xpc_array_append_value(entities, entity);
	xpc_release(entity);
}

static void handleImageEntities(xpc_connection_t peer, xpc_object_t message, xpc_object_t reply)
{
	const char* name = xpc_dictionary_get_string(message, DA_KEY_NAME);
	if (name == NULL)
		return;
	bool whole;
	DAMedia* media = DAModelFindName(name, &whole);
	const uid_t requester = xpc_connection_get_euid(peer);
	if (media == NULL || media->root || (requester != 0 && requester != media->owner))
		return;

	xpc_object_t entities = xpc_array_create(NULL, 0);
	if (entities == NULL)
		return;
	appendImageEntity(entities, media, true);
	appendImageEntity(entities, media, false);
	xpc_dictionary_set_value(reply, DA_KEY_ENTITIES, entities);
	xpc_release(entities);
}

static void startOperation(const char* op, uid_t requester, xpc_object_t message, xpc_object_t reply, DAReplySend send)
{
	++g_activeOperations;
	setIdle(false);
	if (strcmp(op, DA_OP_UNMOUNT) == 0)
		DAOperationUnmount(requester, message, reply, send);
	else
		DAOperationEject(requester, message, reply, send);
}

static void handleMessage(xpc_connection_t peer, xpc_object_t message)
{
	const char* op = xpc_dictionary_get_string(message, DA_KEY_OP);
	xpc_object_t reply = xpc_dictionary_create_reply(message);

	if (reply == NULL)
		return;

	if (op != NULL && strcmp(op, DA_OP_DESCRIBE) == 0)
		handleDescribe(message, reply);
	else if (op != NULL && strcmp(op, DA_OP_LOOKUP_PATH) == 0)
		handleLookupPath(message, reply);
	else if (op != NULL && strcmp(op, DA_OP_ATTACH_IMAGE) == 0)
		handleAttachImage(peer, message, reply);
	else if (op != NULL && strcmp(op, DA_OP_IMAGE_SOURCE) == 0)
		handleImageSource(peer, message, reply);
	else if (op != NULL && strcmp(op, DA_OP_IMAGE_DESCRIPTOR) == 0)
		handleImageDescriptor(peer, message, reply);
	else if (op != NULL && strcmp(op, DA_OP_IMAGE_ENTITIES) == 0)
		handleImageEntities(peer, message, reply);
	else if (op != NULL && strcmp(op, DA_OP_IMAGE_LIST) == 0)
		handleImageList(peer, reply);
	else if (op != NULL && strcmp(op, DA_OP_HELLO) == 0)
		handleHello(peer, reply);
	else if (op != NULL && (strcmp(op, DA_OP_UNMOUNT) == 0 || strcmp(op, DA_OP_EJECT) == 0))
	{
		// replies when it is done
		xpc_retain(peer);
		startOperation(op, xpc_connection_get_euid(peer), message, reply, ^(xpc_object_t done) {
			xpc_connection_send_message(peer, done);
			xpc_release(peer);
		});
		xpc_release(reply);
		return;
	}
	else
		replyStatus(reply, kDAReturnUnsupported);

	xpc_connection_send_message(peer, reply);
	xpc_release(reply);
}

static void acceptPeer(xpc_connection_t peer)
{
	xpc_connection_set_event_handler(peer, ^(xpc_object_t message) {
		if (message == XPC_ERROR_CONNECTION_INVALID)
		{
			dispatch_async(g_queue, ^{
				unsubscribe(peer);
			});
			return;
		}
		if (xpc_get_type(message) != XPC_TYPE_DICTIONARY)
			return;
		xpc_retain(peer);
		xpc_retain(message);
		dispatch_async(g_queue, ^{
			handleMessage(peer, message);
			xpc_release(message);
			xpc_release(peer);
		});
	});
	xpc_connection_resume(peer);
}

// The message service (DAProtocol.h). A request is turned into the XPC dictionary the handlers take, and their reply back
// into a property list.
static void sendMessageReply(mach_port_t port, xpc_object_t reply)
{
	CFMutableDictionaryRef values = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	xpc_dictionary_apply(reply, ^bool(const char* key, xpc_object_t value) {
		xpc_type_t type = xpc_get_type(value);
		CFTypeRef object = NULL;
		if (type == XPC_TYPE_STRING)
			object = CFStringCreateWithCString(NULL, xpc_string_get_string_ptr(value), kCFStringEncodingUTF8);
		else if (type == XPC_TYPE_DATA)
			object = CFDataCreate(NULL, xpc_data_get_bytes_ptr(value), xpc_data_get_length(value));
		else if (type == XPC_TYPE_INT64)
		{
			long long number = xpc_int64_get_value(value);
			object = CFNumberCreate(NULL, kCFNumberLongLongType, &number);
		}
		CFStringRef name = CFStringCreateWithCString(NULL, key, kCFStringEncodingUTF8);
		if (object != NULL && name != NULL)
			CFDictionarySetValue(values, name, object);
		if (object != NULL)
			CFRelease(object);
		if (name != NULL)
			CFRelease(name);
		return true;
	});

	CFDataRef data = CFPropertyListCreateData(NULL, values, kCFPropertyListBinaryFormat_v1_0, 0, NULL);
	CFRelease(values);
	DAMessage* message = calloc(1, sizeof(DAMessage));
	if (data != NULL && message != NULL && CFDataGetLength(data) <= DA_MESSAGE_LIMIT)
	{
		uint32_t length = (uint32_t) CFDataGetLength(data);
		for (int i = 0; i < 4; i++)
			message->length[i] = (uint8_t) (length >> (24 - 8 * i));
		memcpy(message->bytes, CFDataGetBytePtr(data), length);
		message->header.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0);
		message->header.msgh_size = (mach_msg_size_t) ((sizeof(mach_msg_header_t) + 4 + length + 3) & ~3u);
		message->header.msgh_remote_port = port;
		message->header.msgh_id = DA_MESSAGE_ID;
		// (a send to a send-once right does not block)
		if (mach_msg(&message->header, MACH_SEND_MSG, message->header.msgh_size, 0, MACH_PORT_NULL,
				MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL) != MACH_MSG_SUCCESS)
			mach_port_deallocate(mach_task_self(), port);
	}
	else
		mach_port_deallocate(mach_task_self(), port);
	free(message);
	if (data != NULL)
		CFRelease(data);
}

static void setRequestString(xpc_object_t request, CFDictionaryRef values, CFStringRef name, const char* key)
{
	char text[MAXPATHLEN];
	CFTypeRef value = CFDictionaryGetValue(values, name);
	if (value != NULL && CFGetTypeID(value) == CFStringGetTypeID() &&
		CFStringGetCString(value, text, sizeof(text), kCFStringEncodingUTF8))
		xpc_dictionary_set_string(request, key, text);
}

static void handleMachRequest(mach_port_t port, uid_t requester, CFDictionaryRef values)
{
	xpc_object_t request = xpc_dictionary_create(NULL, NULL, 0);
	xpc_object_t reply = xpc_dictionary_create(NULL, NULL, 0);
	setRequestString(request, values, CFSTR(DA_KEY_OP), DA_KEY_OP);
	setRequestString(request, values, CFSTR(DA_KEY_NAME), DA_KEY_NAME);
	setRequestString(request, values, CFSTR(DA_KEY_PATH), DA_KEY_PATH);
	long long options = 0;
	CFTypeRef number = CFDictionaryGetValue(values, CFSTR(DA_KEY_OPTIONS));
	if (number != NULL && CFGetTypeID(number) == CFNumberGetTypeID() && CFNumberGetValue(number, kCFNumberLongLongType, &options))
		xpc_dictionary_set_uint64(request, DA_KEY_OPTIONS, (uint64_t) options);

	const char* op = xpc_dictionary_get_string(request, DA_KEY_OP);
	if (op != NULL && (strcmp(op, DA_OP_UNMOUNT) == 0 || strcmp(op, DA_OP_EJECT) == 0))
	{
		startOperation(op, requester, request, reply, ^(xpc_object_t done) {
			sendMessageReply(port, done);
		});
	}
	else
	{
		if (op != NULL && strcmp(op, DA_OP_DESCRIBE) == 0)
			handleDescribe(request, reply);
		else if (op != NULL && strcmp(op, DA_OP_LOOKUP_PATH) == 0)
			handleLookupPath(request, reply);
		else
			replyStatus(reply, kDAReturnUnsupported);
		sendMessageReply(port, reply);
	}
	xpc_release(request);
	xpc_release(reply);
}

static void receiveMachRequest(mach_port_t service)
{
	struct
	{
		DAMessage message;
		mach_msg_max_trailer_t trailer;
	}* received = calloc(1, sizeof(*received));
	if (received == NULL)
		return;

	mach_msg_header_t* header = &received->message.header;
	kern_return_t error = mach_msg(header, MACH_RCV_MSG | MACH_RCV_TIMEOUT |
		MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT),
		0, sizeof(*received), service, 0, MACH_PORT_NULL);
	if (error == MACH_MSG_SUCCESS)
	{
		mach_msg_audit_trailer_t* trailer = (mach_msg_audit_trailer_t*) ((uint8_t*) header + round_msg(header->msgh_size));
		uint32_t length = 0;
		for (int i = 0; i < 4; i++)
			length = length << 8 | received->message.length[i];

		CFDictionaryRef values = NULL;
		if (header->msgh_id == DA_MESSAGE_ID && !(header->msgh_bits & MACH_MSGH_BITS_COMPLEX) && length <= DA_MESSAGE_LIMIT &&
			sizeof(mach_msg_header_t) + 4 + length <= header->msgh_size)
		{
			CFDataRef data = CFDataCreate(NULL, received->message.bytes, length);
			values = CFPropertyListCreateWithData(NULL, data, kCFPropertyListImmutable, NULL, NULL);
			CFRelease(data);
		}
		if (values != NULL && CFGetTypeID(values) == CFDictionaryGetTypeID() &&
			MACH_MSGH_BITS_REMOTE(header->msgh_bits) == MACH_MSG_TYPE_MOVE_SEND_ONCE)
			handleMachRequest(header->msgh_remote_port, trailer->msgh_audit.val[1], values);
		else
			mach_msg_destroy(header);
		if (values != NULL)
			CFRelease(values);
	}
	free(received);
}

static void startMessageService(dispatch_queue_t queue)
{
	mach_port_t service = MACH_PORT_NULL;
	if (bootstrap_check_in(bootstrap_port, DA_MESSAGE_SERVICE_NAME, &service) != KERN_SUCCESS)
		return;
	dispatch_source_t source = dispatch_source_create(DISPATCH_SOURCE_TYPE_MACH_RECV, service, 0, queue);
	dispatch_source_set_event_handler(source, ^{
		receiveMachRequest(service);
	});
	dispatch_resume(source);
}

void DAServerStart(dispatch_queue_t queue)
{
	g_queue = queue;
	startMessageService(queue);

	xpc_connection_t listener = xpc_connection_create_mach_service(DA_SERVICE_NAME, queue,
		XPC_CONNECTION_MACH_SERVICE_LISTENER);
	xpc_connection_set_event_handler(listener, ^(xpc_object_t peer) {
		if (xpc_get_type(peer) == XPC_TYPE_CONNECTION)
			acceptPeer((xpc_connection_t) peer);
	});
	xpc_connection_resume(listener);
}
