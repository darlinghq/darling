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

// The distributed notification daemon: routes the notifications posted to CoreFoundation's distributed center (and
// NSDistributedNotificationCenter) to the registrations of every connected process. launchd starts it on the first
// lookup of the service; the container has only the system domain, so it is a LaunchDaemon and every process of the
// container is a client. The messages are described in CoreFoundation/CFDistributedNotification_Private.h.

#include <CoreFoundation/CoreFoundation.h>
#include <CoreFoundation/CFDistributedNotification_Private.h>
#include <dispatch/dispatch.h>
#include <mach/mach.h>
#include <servers/bootstrap.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <xpc/xpc.h>

#ifndef CFDN_MACH_SERVICE_NAME
#define CFDN_MACH_SERVICE_NAME "com.apple.distributed_notifications.mach"
#define CFDN_MACH_MSGID 0x4346444e
#define CFDN_MACH_MSGID_REPLY (CFDN_MACH_MSGID + 1)
#define CFDN_MACH_MAX_PAYLOAD (CFDN_MAX_USERINFO + 1024 * 1024)
#endif

typedef struct {
	mach_msg_header_t header;
	mach_msg_body_t body;
	mach_msg_port_descriptor_t port;
	uint8_t length[4];
} CFDNMachHead;

typedef struct {
	int64_t id;
	char *name;     // NULL: any
	char *object;   // NULL: any
	int behavior;
} Registration;

typedef struct Client {
	xpc_connection_t connection;   // NULL for Mach clients
	mach_port_t machPort;          // send right to client's receive port
	mach_port_t serverPort;        // receive right for this client's requests
	dispatch_source_t recvSource;
	dispatch_source_t deathSource;
	Registration *registrations;
	size_t count, capacity;
	bool suspended;
	struct Client *next;
} Client;

// Everything below runs on this serial queue.
static Client *gClients;
static mach_port_t gMachServicePort = MACH_PORT_NULL;

static void removeClient(Client *client) {
	for (Client **p = &gClients; *p != NULL; p = &(*p)->next) {
		if (*p == client) {
			*p = client->next;
			break;
		}
	}
	for (size_t i = 0; i < client->count; i++) {
		free(client->registrations[i].name);
		free(client->registrations[i].object);
	}
	free(client->registrations);
	if (client->connection != NULL) {
		xpc_release(client->connection);
	} else {
		if (client->recvSource != NULL) {
			dispatch_source_cancel(client->recvSource);
			dispatch_release(client->recvSource);
		}
		if (client->deathSource != NULL) {
			dispatch_source_cancel(client->deathSource);
			dispatch_release(client->deathSource);
		}
	}
	free(client);
}

static void addRegistration(Client *client, int64_t id, int behavior, char *name, char *object) {
	if (client->count >= CFDN_MAX_REGISTRATIONS) { free(name); free(object); return; }
	if (client->count == client->capacity) {
		size_t cap = client->capacity ? client->capacity * 2 : 8;
		Registration *grown = realloc(client->registrations, cap * sizeof(Registration));
		if (!grown) { free(name); free(object); return; }
		client->registrations = grown; client->capacity = cap;
	}
	client->registrations[client->count++] = (Registration){ id, name, object, behavior };
}

static void removeRegistrationById(Client *client, int64_t wanted) {
	for (size_t i = 0; i < client->count; ) {
		if (client->registrations[i].id != wanted) { i++; continue; }
		free(client->registrations[i].name); free(client->registrations[i].object);
		client->registrations[i] = client->registrations[--client->count];
	}
}

static CFDictionaryRef cfdnMachParse(const mach_msg_header_t *msg, mach_port_t *outPort) {
	if (outPort != NULL) *outPort = MACH_PORT_NULL;
	if (!(msg->msgh_bits & MACH_MSGH_BITS_COMPLEX) || msg->msgh_size < sizeof(CFDNMachHead))
		return NULL;
	const CFDNMachHead *head = (const CFDNMachHead *)msg;
	if (head->body.msgh_descriptor_count != 1 || head->port.type != MACH_MSG_PORT_DESCRIPTOR)
		return NULL;
	uint32_t len = 0;
	for (int i = 0; i < 4; i++) len |= (uint32_t)head->length[i] << (8 * i);
	if (len > msg->msgh_size - sizeof(CFDNMachHead) || len > CFDN_MACH_MAX_PAYLOAD)
		return NULL;
	CFDictionaryRef dict = NULL;
	if (len > 0) {
		CFDataRef data = CFDataCreateWithBytesNoCopy(kCFAllocatorDefault, (const UInt8 *)(head + 1), (CFIndex)len, kCFAllocatorNull);
		CFPropertyListRef plist = data != NULL ? CFPropertyListCreateWithData(kCFAllocatorDefault, data, kCFPropertyListImmutable, NULL, NULL) : NULL;
		if (data != NULL) CFRelease(data);
		if (plist == NULL || CFGetTypeID(plist) != CFDictionaryGetTypeID()) {
			if (plist != NULL) CFRelease(plist);
			return NULL;
		}
		dict = (CFDictionaryRef)plist;
	} else {
		dict = CFDictionaryCreate(kCFAllocatorDefault, NULL, NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	}
	if (outPort != NULL) *outPort = head->port.name;
	return dict;
}

static kern_return_t cfdnMachSendDict(mach_port_t dest, mach_msg_id_t msgid, mach_msg_type_name_t destDisp,
                                      CFDictionaryRef dict, mach_port_t port, mach_msg_type_name_t portDisp,
                                      mach_msg_timeout_t timeout) {
	CFDataRef plist = dict != NULL ? CFPropertyListCreateData(kCFAllocatorDefault, dict, kCFPropertyListBinaryFormat_v1_0, 0, NULL) : NULL;
	CFIndex len = plist != NULL ? CFDataGetLength(plist) : 0;
	if (len < 0 || (uint64_t)len > CFDN_MACH_MAX_PAYLOAD) {
		if (plist != NULL) CFRelease(plist);
		return KERN_RESOURCE_SHORTAGE;
	}
	mach_msg_size_t size = (mach_msg_size_t)((sizeof(CFDNMachHead) + (size_t)len + 3) & ~(size_t)3);
	CFDNMachHead *head = calloc(1, size);
	if (head == NULL) { if (plist) CFRelease(plist); return KERN_RESOURCE_SHORTAGE; }
	head->header.msgh_bits = MACH_MSGH_BITS(destDisp, 0) | MACH_MSGH_BITS_COMPLEX;
	head->header.msgh_size = size; head->header.msgh_remote_port = dest; head->header.msgh_id = msgid;
	head->body.msgh_descriptor_count = 1; head->port.name = port;
	head->port.disposition = port != MACH_PORT_NULL ? portDisp : MACH_MSG_TYPE_COPY_SEND;
	head->port.type = MACH_MSG_PORT_DESCRIPTOR;
	for (int i = 0; i < 4; i++) head->length[i] = (uint8_t)((uint32_t)len >> (8 * i));
	if (plist) { memcpy(head + 1, CFDataGetBytePtr(plist), (size_t)len); CFRelease(plist); }
	kern_return_t kr = mach_msg(&head->header, MACH_SEND_MSG | MACH_SEND_TIMEOUT, size, 0, MACH_PORT_NULL, timeout, MACH_PORT_NULL);
	free(head);
	return kr;
}

static void cfdnSetCF(CFMutableDictionaryRef dict, CFStringRef key, CFTypeRef val) {
	if (val) { CFDictionarySetValue(dict, key, val); CFRelease(val); }
}

static void deliverToMachClient(Client *client, const int64_t *idList, size_t idCount, const char *name,
                                const char *object, const void *userInfoBytes, size_t userInfoLen) {
	CFMutableDictionaryRef dict = CFDictionaryCreateMutable(kCFAllocatorDefault, 5, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFMutableArrayRef ids = CFArrayCreateMutable(kCFAllocatorDefault, (CFIndex)idCount, &kCFTypeArrayCallBacks);
	if (!dict || !ids) { if (dict) CFRelease(dict); if (ids) CFRelease(ids); return; }
	int64_t op = CFDN_OP_DELIVER;
	cfdnSetCF(dict, CFSTR(CFDN_KEY_OP), CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt64Type, &op));
	for (size_t i = 0; i < idCount; i++) {
		CFNumberRef n = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt64Type, &idList[i]);
		if (n) { CFArrayAppendValue(ids, n); CFRelease(n); }
	}
	cfdnSetCF(dict, CFSTR(CFDN_KEY_IDS), ids);
	cfdnSetCF(dict, CFSTR(CFDN_KEY_NAME), CFStringCreateWithCString(kCFAllocatorDefault, name, kCFStringEncodingUTF8));
	if (object) cfdnSetCF(dict, CFSTR(CFDN_KEY_OBJECT), CFStringCreateWithCString(kCFAllocatorDefault, object, kCFStringEncodingUTF8));
	if (userInfoBytes && userInfoLen > 0) cfdnSetCF(dict, CFSTR(CFDN_KEY_USERINFO), CFDataCreate(kCFAllocatorDefault, (const UInt8 *)userInfoBytes, (CFIndex)userInfoLen));
	cfdnMachSendDict(client->machPort, CFDN_MACH_MSGID, MACH_MSG_TYPE_COPY_SEND, dict, MACH_PORT_NULL, 0, 500);
	CFRelease(dict);
}

static void postNotification(const char *name, const char *object, const void *userInfoBytes, size_t userInfoLen, bool immediate) {
	for (Client *client = gClients; client != NULL; client = client->next) {
		int64_t *matchIds = NULL;
		size_t matchCount = 0;
		for (size_t i = 0; i < client->count; i++) {
			Registration *r = &client->registrations[i];
			if ((r->name && strcmp(r->name, name) != 0) || (r->object && (!object || strcmp(r->object, object) != 0))) continue;
			if (!CFDN_ShouldDeliver(client->suspended, immediate, r->behavior)) continue;
			if (!matchIds && !(matchIds = calloc(client->count, sizeof(int64_t)))) break;
			matchIds[matchCount++] = r->id;
		}
		if (matchCount == 0) { free(matchIds); continue; }
		if (client->connection != NULL) {
			xpc_object_t ids = xpc_array_create(NULL, 0);
			for (size_t i = 0; i < matchCount; i++) xpc_array_set_int64(ids, XPC_ARRAY_APPEND, matchIds[i]);
			xpc_object_t d = xpc_dictionary_create(NULL, NULL, 0);
			xpc_dictionary_set_int64(d, CFDN_KEY_OP, CFDN_OP_DELIVER);
			xpc_dictionary_set_value(d, CFDN_KEY_IDS, ids);
			xpc_dictionary_set_string(d, CFDN_KEY_NAME, name);
			if (object) xpc_dictionary_set_string(d, CFDN_KEY_OBJECT, object);
			if (userInfoBytes && userInfoLen > 0) xpc_dictionary_set_data(d, CFDN_KEY_USERINFO, userInfoBytes, userInfoLen);
			xpc_connection_send_message(client->connection, d);
			xpc_release(d); xpc_release(ids);
		} else {
			deliverToMachClient(client, matchIds, matchCount, name, object, userInfoBytes, userInfoLen);
		}
		free(matchIds);
	}
}

// A string argument: absent is allowed (NULL), a longer or non-string one is not.
static bool optionalString(xpc_object_t message, const char *key, char **out) {
	xpc_object_t value = xpc_dictionary_get_value(message, key);
	*out = NULL;
	if (value == NULL) return true;
	if (xpc_get_type(value) != XPC_TYPE_STRING || xpc_string_get_length(value) > CFDN_MAX_STRING) return false;
	*out = strdup(xpc_string_get_string_ptr(value));
	return *out != NULL;
}

static bool cfOptionalStringDup(CFDictionaryRef dict, CFStringRef key, char **out) {
	*out = NULL;
	CFTypeRef val = CFDictionaryGetValue(dict, key);
	if (val == NULL) return true;
	if (CFGetTypeID(val) != CFStringGetTypeID()) return false;
	char buf[CFDN_MAX_STRING + 1]; CFIndex used = 0;
	if (!CFStringGetCString((CFStringRef)val, buf, sizeof(buf), kCFStringEncodingUTF8)) return false;
	CFStringGetBytes((CFStringRef)val, CFRangeMake(0, CFStringGetLength((CFStringRef)val)), kCFStringEncodingUTF8, 0, false, NULL, 0, &used);
	if (used > CFDN_MAX_STRING || strlen(buf) != (size_t)used) return false;
	*out = strdup(buf);
	return *out != NULL;
}

static void handleAdd(Client *client, xpc_object_t message) {
	xpc_object_t id = xpc_dictionary_get_value(message, CFDN_KEY_ID);
	xpc_object_t behavior = xpc_dictionary_get_value(message, CFDN_KEY_BEHAVIOR);
	if (id == NULL || xpc_get_type(id) != XPC_TYPE_INT64 || behavior == NULL || xpc_get_type(behavior) != XPC_TYPE_INT64) return;
	char *name, *object;
	if (!optionalString(message, CFDN_KEY_NAME, &name)) return;
	if (!optionalString(message, CFDN_KEY_OBJECT, &object)) {
		free(name);
		return;
	}
	addRegistration(client, xpc_int64_get_value(id), (int)xpc_int64_get_value(behavior), name, object);
}

static void handleRemove(Client *client, xpc_object_t message) {
	xpc_object_t id = xpc_dictionary_get_value(message, CFDN_KEY_ID);
	if (id == NULL || xpc_get_type(id) != XPC_TYPE_INT64) return;
	removeRegistrationById(client, xpc_int64_get_value(id));
}

static void handlePost(xpc_object_t message) {
	xpc_object_t nameValue = xpc_dictionary_get_value(message, CFDN_KEY_NAME);
	if (nameValue == NULL || xpc_get_type(nameValue) != XPC_TYPE_STRING || xpc_string_get_length(nameValue) > CFDN_MAX_STRING) return;
	const char *name = xpc_string_get_string_ptr(nameValue);
	const char *object = NULL;
	xpc_object_t objectValue = xpc_dictionary_get_value(message, CFDN_KEY_OBJECT);
	if (objectValue != NULL) {
		if (xpc_get_type(objectValue) != XPC_TYPE_STRING || xpc_string_get_length(objectValue) > CFDN_MAX_STRING) return;
		object = xpc_string_get_string_ptr(objectValue);
	}
	const void *bytes = NULL;
	size_t len = 0;
	xpc_object_t userInfo = xpc_dictionary_get_value(message, CFDN_KEY_USERINFO);
	if (userInfo != NULL) {
		if (xpc_get_type(userInfo) != XPC_TYPE_DATA || xpc_data_get_length(userInfo) > CFDN_MAX_USERINFO) return;
		bytes = xpc_data_get_bytes_ptr(userInfo);
		len = xpc_data_get_length(userInfo);
	}
	postNotification(name, object, bytes, len, xpc_dictionary_get_bool(message, CFDN_KEY_IMMEDIATE));
}

static void handleMessage(Client *client, xpc_object_t message) {
	xpc_object_t opValue = xpc_dictionary_get_value(message, CFDN_KEY_OP);
	if (opValue == NULL || xpc_get_type(opValue) != XPC_TYPE_INT64) return;
	switch (xpc_int64_get_value(opValue)) {
	case CFDN_OP_HELLO: {
		xpc_object_t reply = xpc_dictionary_create_reply(message);
		if (reply != NULL) {
			xpc_connection_send_message(client->connection, reply);
			xpc_release(reply);
		}
		break;
	}
	case CFDN_OP_ADD:
		handleAdd(client, message);
		break;
	case CFDN_OP_REMOVE:
		handleRemove(client, message);
		break;
	case CFDN_OP_SUSPEND:
		client->suspended = xpc_dictionary_get_bool(message, CFDN_KEY_SUSPENDED);
		break;
	case CFDN_OP_POST:
		handlePost(message);
		break;
	default:
		break;
	}
}

static void drainMachPort(mach_port_t port, void (^handler)(mach_msg_header_t *msg)) {
	mach_msg_size_t cap = 16384;
	mach_msg_header_t *buf = malloc(cap);
	while (buf != NULL) {
		kern_return_t kr = mach_msg(buf, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_LARGE, 0, cap, port, 0, MACH_PORT_NULL);
		if (kr == MACH_RCV_TOO_LARGE) {
			mach_msg_size_t maxCap = (mach_msg_size_t)(CFDN_MACH_MAX_PAYLOAD + sizeof(CFDNMachHead) + MAX_TRAILER_SIZE);
			mach_msg_header_t *next = buf->msgh_size <= maxCap ? realloc(buf, buf->msgh_size + MAX_TRAILER_SIZE) : NULL;
			if (next == NULL) {
				uint8_t drop[64];
				if (mach_msg((mach_msg_header_t *)drop, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof(drop), port, 0, MACH_PORT_NULL) == MACH_RCV_TIMED_OUT) break;
				continue;
			}
			buf = next; cap = buf->msgh_size + MAX_TRAILER_SIZE;
			continue;
		}
		if (kr != MACH_MSG_SUCCESS) break;
		handler(buf);
	}
	free(buf);
}

static bool cfGetInt64(CFDictionaryRef dict, CFStringRef key, int64_t *out) {
	CFTypeRef v = CFDictionaryGetValue(dict, key);
	return v != NULL && CFGetTypeID(v) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)v, kCFNumberSInt64Type, out);
}

static void handleMachClientDict(Client *client, CFDictionaryRef dict) {
	int64_t op = -1;
	if (!cfGetInt64(dict, CFSTR(CFDN_KEY_OP), &op)) return;
	if (op == CFDN_OP_ADD) {
		int64_t id = 0, behavior = 0; char *name, *object;
		if (!cfGetInt64(dict, CFSTR(CFDN_KEY_ID), &id) || !cfGetInt64(dict, CFSTR(CFDN_KEY_BEHAVIOR), &behavior)) return;
		if (!cfOptionalStringDup(dict, CFSTR(CFDN_KEY_NAME), &name)) return;
		if (!cfOptionalStringDup(dict, CFSTR(CFDN_KEY_OBJECT), &object)) { free(name); return; }
		addRegistration(client, id, (int)behavior, name, object);
	} else if (op == CFDN_OP_REMOVE) {
		int64_t id = 0;
		if (cfGetInt64(dict, CFSTR(CFDN_KEY_ID), &id)) removeRegistrationById(client, id);
	} else if (op == CFDN_OP_SUSPEND) {
		CFTypeRef v = CFDictionaryGetValue(dict, CFSTR(CFDN_KEY_SUSPENDED));
		if (v && CFGetTypeID(v) == CFBooleanGetTypeID()) client->suspended = CFBooleanGetValue((CFBooleanRef)v);
	} else if (op == CFDN_OP_POST) {
		char *name = NULL, *object = NULL; const void *bytes = NULL; size_t len = 0;
		if (!cfOptionalStringDup(dict, CFSTR(CFDN_KEY_NAME), &name) || !name) { free(name); return; }
		if (!cfOptionalStringDup(dict, CFSTR(CFDN_KEY_OBJECT), &object)) { free(name); return; }
		CFTypeRef ui = CFDictionaryGetValue(dict, CFSTR(CFDN_KEY_USERINFO));
		if (ui) {
			if (CFGetTypeID(ui) != CFDataGetTypeID() || CFDataGetLength((CFDataRef)ui) > CFDN_MAX_USERINFO) { free(name); free(object); return; }
			bytes = CFDataGetBytePtr((CFDataRef)ui); len = (size_t)CFDataGetLength((CFDataRef)ui);
		}
		CFTypeRef imm = CFDictionaryGetValue(dict, CFSTR(CFDN_KEY_IMMEDIATE));
		postNotification(name, object, bytes, len, imm && CFGetTypeID(imm) == CFBooleanGetTypeID() && CFBooleanGetValue((CFBooleanRef)imm));
		free(name); free(object);
	}
}

static void handleMachHello(dispatch_queue_t queue, mach_msg_header_t *msg) {
	mach_port_t clientPort = MACH_PORT_NULL;
	mach_port_t replyPort = msg->msgh_remote_port;
	CFDictionaryRef dict = msg->msgh_id == CFDN_MACH_MSGID ? cfdnMachParse(msg, &clientPort) : NULL;
	int64_t op = -1;
	if (dict == NULL || !cfGetInt64(dict, CFSTR(CFDN_KEY_OP), &op) || op != CFDN_OP_HELLO ||
	    clientPort == MACH_PORT_NULL || replyPort == MACH_PORT_NULL) {
		if (dict != NULL) CFRelease(dict);
		mach_msg_destroy(msg);
		return;
	}
	CFRelease(dict);

	mach_port_t serverPort = MACH_PORT_NULL;
	if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &serverPort) != KERN_SUCCESS) {
		mach_port_deallocate(mach_task_self(), clientPort);
		mach_port_deallocate(mach_task_self(), replyPort);
		return;
	}
	Client *client = calloc(1, sizeof(*client));
	dispatch_source_t recvSource = dispatch_source_create(DISPATCH_SOURCE_TYPE_MACH_RECV, serverPort, 0, queue);
	dispatch_source_t deathSource = dispatch_source_create(DISPATCH_SOURCE_TYPE_MACH_SEND, clientPort, DISPATCH_MACH_SEND_DEAD, queue);
	if (client == NULL || recvSource == NULL || deathSource == NULL) {
		if (recvSource != NULL) dispatch_release(recvSource);
		if (deathSource != NULL) dispatch_release(deathSource);
		free(client);
		mach_port_mod_refs(mach_task_self(), serverPort, MACH_PORT_RIGHT_RECEIVE, -1);
		mach_port_deallocate(mach_task_self(), clientPort);
		mach_port_deallocate(mach_task_self(), replyPort);
		return;
	}
	client->machPort = clientPort;
	client->serverPort = serverPort;
	client->recvSource = recvSource;
	client->deathSource = deathSource;
	client->next = gClients;
	gClients = client;

	dispatch_source_set_cancel_handler(recvSource, ^{
		mach_port_mod_refs(mach_task_self(), serverPort, MACH_PORT_RIGHT_RECEIVE, -1);
	});
	dispatch_source_set_event_handler(recvSource, ^{
		drainMachPort(serverPort, ^(mach_msg_header_t *m) {
			mach_port_t extra = MACH_PORT_NULL;
			CFDictionaryRef d = m->msgh_id == CFDN_MACH_MSGID ? cfdnMachParse(m, &extra) : NULL;
			if (d == NULL) { mach_msg_destroy(m); return; }
			if (extra != MACH_PORT_NULL) mach_port_deallocate(mach_task_self(), extra);
			handleMachClientDict(client, d);
			CFRelease(d);
		});
	});
	dispatch_source_set_cancel_handler(deathSource, ^{
		mach_port_deallocate(mach_task_self(), clientPort);
	});
	dispatch_source_set_event_handler(deathSource, ^{
		removeClient(client);
	});
	dispatch_resume(recvSource);
	dispatch_resume(deathSource);

	CFDictionaryRef empty = CFDictionaryCreate(kCFAllocatorDefault, NULL, NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	kern_return_t kr = empty ? cfdnMachSendDict(replyPort, CFDN_MACH_MSGID_REPLY, MACH_MSG_TYPE_MOVE_SEND_ONCE,
	                                            empty, serverPort, MACH_MSG_TYPE_MAKE_SEND, 1000) : KERN_RESOURCE_SHORTAGE;
	if (empty) CFRelease(empty);
	if (kr != KERN_SUCCESS) {
		mach_port_deallocate(mach_task_self(), replyPort);
		removeClient(client);
	}
}

static void startMachListener(dispatch_queue_t queue) {
	if (bootstrap_check_in(bootstrap_port, CFDN_MACH_SERVICE_NAME, &gMachServicePort) != KERN_SUCCESS)
		return;
	dispatch_source_t source = dispatch_source_create(DISPATCH_SOURCE_TYPE_MACH_RECV, gMachServicePort, 0, queue);
	if (source == NULL) {
		mach_port_mod_refs(mach_task_self(), gMachServicePort, MACH_PORT_RIGHT_RECEIVE, -1);
		gMachServicePort = MACH_PORT_NULL;
		return;
	}
	dispatch_source_set_event_handler(source, ^{
		drainMachPort(gMachServicePort, ^(mach_msg_header_t *msg) {
			handleMachHello(queue, msg);
		});
	});
	dispatch_resume(source);
}

int main(void) {
	dispatch_queue_t queue = dispatch_queue_create("com.apple.distnoted", DISPATCH_QUEUE_SERIAL);
	xpc_connection_t listener = xpc_connection_create_mach_service(CFDN_SERVICE_NAME, queue, XPC_CONNECTION_MACH_SERVICE_LISTENER);
	if (listener == NULL) return 1;
	xpc_connection_set_event_handler(listener, ^(xpc_object_t peer) {
		if (xpc_get_type(peer) != XPC_TYPE_CONNECTION) return;
		Client *client = calloc(1, sizeof(Client));
		if (client == NULL) return;
		client->connection = xpc_retain(peer);
		client->next = gClients;
		gClients = client;
		xpc_connection_set_target_queue(peer, queue);
		xpc_connection_set_event_handler(peer, ^(xpc_object_t event) {
			if (xpc_get_type(event) == XPC_TYPE_DICTIONARY) {
				handleMessage(client, event);
			} else if (event == XPC_ERROR_CONNECTION_INVALID || event == XPC_ERROR_CONNECTION_INTERRUPTED) {
				// A client that went away takes its registrations with it.
				removeClient(client);
			}
		});
		xpc_connection_resume(peer);
	});
	xpc_connection_resume(listener);
	startMachListener(queue);
	dispatch_main();
}
