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

// The Mach transport of launchservicesd (LSDMachProtocol.h), for clients without XPC.
//
// Each Mach request is handed to launchservicesd's own XPC service as the same request, so the operations
// are implemented once (launchservicesd.m). Apple events cross between the transports through bridges:
//
// - A process that checks in over Mach gives a send right to its event port. Its registration gets an
//   anonymous XPC listener in its place, whose endpoint launchservicesd hands out as usual; an event that
//   arrives there is sent on to the port as an LSD_MACH_MSGID_EVENT message, and the answer is sent back.
//   The registration goes over an XPC connection of its own, which is closed when the port dies, and with
//   it the registration.
// - A lookup over Mach answers with a send right to a bridge port that takes LSD_MACH_MSGID_EVENT messages
//   and passes each to the found endpoint over XPC. The port goes away when its last send right does.
//
// The accessibility ports (LSD_OP_AX_CHECKIN, LSD_OP_AX_LOOKUP) exist in this transport only and are kept here: the
// audit trailer of a request that was handed on would name launchservicesd.

#include <xpc/xpc.h>
#include <dispatch/dispatch.h>
#include <servers/bootstrap.h>
#include <mach/notify.h>
#include <Foundation/Foundation.h>
#include <stdlib.h>
#include <string.h>
#include "../LSDMachProtocol.h"

#import "LSDMachListener.h"

// How long an event delivered through a bridge may take to be answered: the longest an AE sender waits
static const int64_t kBridgeEventTimeoutMs = 10 * 60 * 1000;

enum {
	kErrProcessNotFound = -600,
	kErrTimeout = -1712, // errAETimeout
};

static dispatch_queue_t g_machQueue;
static mach_port_t g_machService;
static xpc_connection_t g_loopback; // requests without a registration of their own

static xpc_connection_t createLoopback(void)
{
	const char* name = getenv(LSD_SERVICE_NAME_OVERRIDE_ENV);
	xpc_connection_t connection = xpc_connection_create_mach_service(name ? name : LSD_SERVICE_NAME, g_machQueue, 0);
	if (connection == NULL)
		return NULL;
	xpc_connection_set_event_handler(connection, ^(xpc_object_t event) {});
	xpc_connection_resume(connection);
	return connection;
}

// Receives every message waiting on a port; the handler takes over the message's rights.
static void drainPort(mach_port_t port, void (^handler)(mach_msg_header_t* message))
{
	mach_msg_size_t capacity = 16384;
	mach_msg_header_t* buffer = malloc(capacity);

	while (buffer != NULL) {
		kern_return_t kr = mach_msg(buffer, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_LARGE |
			MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT),
			0, capacity, port, 0, MACH_PORT_NULL);
		if (kr == MACH_RCV_TOO_LARGE) {
			capacity = buffer->msgh_size + MAX_TRAILER_SIZE;
			free(buffer);
			buffer = malloc(capacity);
			continue;
		}
		if (kr != MACH_MSG_SUCCESS)
			break;
		handler(buffer);
	}
	free(buffer);
}

// --- Dictionaries between the transports ---

static xpc_object_t createXPCDictionary(CFDictionaryRef dictionary)
{
	xpc_object_t result = xpc_dictionary_create(NULL, NULL, 0);
	NSDictionary* dict = (NSDictionary*) dictionary;

	for (NSString* key in dict) {
		id value = [dict objectForKey:key];
		const char* name = [key UTF8String];

		if ([value isKindOfClass:[NSString class]])
			xpc_dictionary_set_string(result, name, [value UTF8String]);
		else if ([value isKindOfClass:[NSNumber class]])
			xpc_dictionary_set_int64(result, name, [value longLongValue]);
		else if ([value isKindOfClass:[NSData class]])
			xpc_dictionary_set_data(result, name, [value bytes], [value length]);
	}
	return result;
}

static CFDictionaryRef createCFDictionary(xpc_object_t dictionary)
{
	NSMutableDictionary* result = [[NSMutableDictionary alloc] init];

	xpc_dictionary_apply(dictionary, ^bool(const char* key, xpc_object_t value) {
		NSString* name = [NSString stringWithUTF8String:key];
		xpc_type_t type = xpc_get_type(value);

		if (type == XPC_TYPE_INT64)
			[result setObject:[NSNumber numberWithLongLong:xpc_int64_get_value(value)] forKey:name];
		else if (type == XPC_TYPE_STRING)
			[result setObject:[NSString stringWithUTF8String:xpc_string_get_string_ptr(value)] forKey:name];
		else if (type == XPC_TYPE_DATA)
			[result setObject:[NSData dataWithBytes:xpc_data_get_bytes_ptr(value) length:xpc_data_get_length(value)]
				forKey:name];
		return true;
	});
	return (CFDictionaryRef) result;
}

static CFDictionaryRef createErrorDictionary(int64_t err)
{
	return (CFDictionaryRef) [[NSDictionary alloc] initWithObjectsAndKeys:[NSNumber numberWithLongLong:err],
		@LSD_KEY_ERR, nil];
}

// --- Events from XPC senders to Mach receivers ---

@interface LSDMachReceiver : NSObject
{
@public
	mach_port_t port;               // send right to the receiver's event port
	xpc_connection_t listener;      // its endpoint stands for the port
	xpc_connection_t registration;  // the connection its check-in went over
	dispatch_source_t deathSource;
}
- (void)close;
@end

@implementation LSDMachReceiver
- (void)close
{
	if (deathSource) {
		dispatch_source_cancel(deathSource);
		dispatch_release(deathSource);
		deathSource = NULL;
	}
	if (registration) {
		xpc_connection_cancel(registration);
		xpc_release(registration);
		registration = NULL;
	}
	if (listener) {
		xpc_connection_cancel(listener);
		xpc_release(listener);
		listener = NULL;
	}
	if (port != MACH_PORT_NULL) {
		mach_port_deallocate(mach_task_self(), port);
		port = MACH_PORT_NULL;
	}
}
@end

// Receivers by the port name of their event port (only touched on g_machQueue)
static NSMutableDictionary* g_machReceivers;

// Passes one event that came over XPC on to a Mach receiver and answers it.
static void forwardEventToPort(mach_port_t port, xpc_connection_t peer, xpc_object_t message)
{
	size_t length = 0;
	const void* data = xpc_dictionary_get_data(message, LSD_KEY_EVENT, &length);
	xpc_object_t reply = xpc_dictionary_create_reply(message);
	int64_t err = kErrProcessNotFound;

	if (data != NULL) {
		CFMutableDictionaryRef request = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
			&kCFTypeDictionaryValueCallBacks);
		lsdMachSetData(request, LSD_KEY_EVENT, data, length);
		CFDictionaryRef answer = lsdMachCall(port, LSD_MACH_MSGID_EVENT, request, MACH_PORT_NULL, 0,
			kBridgeEventTimeoutMs, NULL);
		CFRelease(request);

		if (answer != NULL) {
			err = lsdMachGetInt64(answer, LSD_KEY_ERR);
			CFDataRef replyEvent = lsdMachGetData(answer, LSD_KEY_REPLY);
			if (reply != NULL && replyEvent != NULL)
				xpc_dictionary_set_data(reply, LSD_KEY_REPLY, CFDataGetBytePtr(replyEvent), CFDataGetLength(replyEvent));
			CFRelease(answer);
		} else {
			mach_port_type_t type = 0;
			if (mach_port_type(mach_task_self(), port, &type) == KERN_SUCCESS && !(type & MACH_PORT_TYPE_DEAD_NAME))
				err = kErrTimeout;
		}
	}
	if (reply != NULL) {
		xpc_dictionary_set_data(reply, LSD_KEY_AUDIT_TOKEN, "", 0);
		xpc_dictionary_set_int64(reply, LSD_KEY_ERR, err);
		xpc_connection_send_message(peer, reply);
		xpc_release(reply);
	}
}

static LSDMachReceiver* createReceiver(mach_port_t port)
{
	LSDMachReceiver* receiver = [[LSDMachReceiver alloc] init];
	receiver->port = port;

	receiver->listener = xpc_connection_create(NULL, g_machQueue);
	xpc_connection_set_event_handler(receiver->listener, ^(xpc_object_t peer) {
		if (xpc_get_type(peer) != XPC_TYPE_CONNECTION)
			return;
		xpc_connection_set_event_handler((xpc_connection_t) peer, ^(xpc_object_t message) {
			if (xpc_get_type(message) != XPC_TYPE_DICTIONARY)
				return;
			// The receiver may take its time: the wait is not on the queue of the listener.
			mach_port_mod_refs(mach_task_self(), port, MACH_PORT_RIGHT_SEND, 1);
			xpc_retain(peer);
			xpc_retain(message);
			dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
				forwardEventToPort(port, (xpc_connection_t) peer, message);
				xpc_release(message);
				xpc_release(peer);
				mach_port_deallocate(mach_task_self(), port);
			});
		});
		xpc_connection_resume((xpc_connection_t) peer);
	});
	xpc_connection_resume(receiver->listener);

	receiver->registration = createLoopback();

	// When the receiver's port dies, so does its registration.
	receiver->deathSource = dispatch_source_create(DISPATCH_SOURCE_TYPE_MACH_SEND, port, DISPATCH_MACH_SEND_DEAD,
		g_machQueue);
	if (receiver->deathSource != NULL) {
		dispatch_source_set_event_handler(receiver->deathSource, ^{
			NSNumber* key = [NSNumber numberWithUnsignedInt:port];
			LSDMachReceiver* gone = [g_machReceivers objectForKey:key];
			[gone close];
			[g_machReceivers removeObjectForKey:key];
		});
		dispatch_resume(receiver->deathSource);
	}
	return [receiver autorelease];
}

// --- Events from Mach senders to XPC receivers ---

// A bridge port: events sent to it go to the endpoint; it is closed when no send right is left.
static void openBridge(xpc_object_t endpoint, mach_port_t* outPort)
{
	mach_port_t port = MACH_PORT_NULL;
	*outPort = MACH_PORT_NULL;

	if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port) != KERN_SUCCESS)
		return;
	if (mach_port_insert_right(mach_task_self(), port, port, MACH_MSG_TYPE_MAKE_SEND) != KERN_SUCCESS) {
		mach_port_mod_refs(mach_task_self(), port, MACH_PORT_RIGHT_RECEIVE, -1);
		return;
	}
	mach_port_t previous = MACH_PORT_NULL;
	mach_port_request_notification(mach_task_self(), port, MACH_NOTIFY_NO_SENDERS, 0, port,
		MACH_MSG_TYPE_MAKE_SEND_ONCE, &previous);

	xpc_connection_t connection = xpc_connection_create_from_endpoint((xpc_endpoint_t) endpoint);
	if (connection != NULL) {
		xpc_connection_set_event_handler(connection, ^(xpc_object_t e) {});
		xpc_connection_resume(connection);
	}

	dispatch_source_t source = dispatch_source_create(DISPATCH_SOURCE_TYPE_MACH_RECV, port, 0, g_machQueue);
	dispatch_source_set_event_handler(source, ^{
		drainPort(port, ^(mach_msg_header_t* message) {
			if (message->msgh_id == MACH_NOTIFY_NO_SENDERS) {
				dispatch_source_cancel(source);
				return;
			}
			mach_port_t replyPort = message->msgh_remote_port;
			mach_msg_id_t msgid = message->msgh_id;
			CFDictionaryRef dictionary = NULL;
			mach_port_t extra = MACH_PORT_NULL;

			if (msgid != LSD_MACH_MSGID_EVENT || !lsdMachParse(message, &dictionary, &extra)) {
				mach_msg_destroy(message);
				return;
			}
			if (extra != MACH_PORT_NULL)
				mach_port_deallocate(mach_task_self(), extra);

			CFDataRef event = lsdMachGetData(dictionary, LSD_KEY_EVENT);
			if (connection == NULL || event == NULL) {
				CFDictionaryRef answer = createErrorDictionary(kErrProcessNotFound);
				if (replyPort != MACH_PORT_NULL)
					lsdMachReply(replyPort, msgid, answer, MACH_PORT_NULL, 0);
				CFRelease(answer);
				CFRelease(dictionary);
				return;
			}

			xpc_object_t request = xpc_dictionary_create(NULL, NULL, 0);
			xpc_dictionary_set_data(request, LSD_KEY_EVENT, CFDataGetBytePtr(event), CFDataGetLength(event));
			xpc_dictionary_set_data(request, LSD_KEY_AUDIT_TOKEN, "", 0);
			CFRelease(dictionary);
			xpc_connection_send_message_with_reply(connection, request, g_machQueue, ^(xpc_object_t reply) {
				if (replyPort == MACH_PORT_NULL)
					return;
				CFDictionaryRef answer = xpc_get_type(reply) == XPC_TYPE_DICTIONARY ? createCFDictionary(reply)
					: createErrorDictionary(kErrProcessNotFound);
				lsdMachReply(replyPort, msgid, answer, MACH_PORT_NULL, 0);
				CFRelease(answer);
			});
			xpc_release(request);
		});
	});
	dispatch_source_set_cancel_handler(source, ^{
		if (connection != NULL) {
			xpc_connection_cancel(connection);
			xpc_release(connection);
		}
		mach_port_mod_refs(mach_task_self(), port, MACH_PORT_RIGHT_RECEIVE, -1);
		dispatch_release(source);
	});
	dispatch_resume(source);
	*outPort = port;
}

// --- Accessibility ports ---

@interface LSDAccessibilityServer : NSObject
{
@public
	mach_port_t port;       // send right, released when deathSource is cancelled
	unsigned int pidVersion;
	dispatch_source_t deathSource;
}
@end

@implementation LSDAccessibilityServer
- (void)dealloc
{
	dispatch_source_cancel(deathSource);
	dispatch_release(deathSource);
	[super dealloc];
}
@end

// By process ID (only touched on g_machQueue)
static NSMutableDictionary* g_accessibilityServers;

// Takes over the send right. The sender is the one the message's Mach trailer names, which it cannot write.
static void checkInAccessibilityServer(const mach_msg_header_t* message, mach_port_t port)
{
	const mach_msg_audit_trailer_t* trailer =
		(const mach_msg_audit_trailer_t*) ((const char*) message + round_msg(message->msgh_size));
	pid_t pid = trailer->msgh_trailer_size >= sizeof(*trailer) ? (pid_t) trailer->msgh_audit.val[5] : 0;
	dispatch_source_t source = pid > 0 && MACH_PORT_VALID(port) ?
		dispatch_source_create(DISPATCH_SOURCE_TYPE_MACH_SEND, port, DISPATCH_MACH_SEND_DEAD, g_machQueue) : NULL;

	if (source == NULL) {
		if (MACH_PORT_VALID(port))
			mach_port_deallocate(mach_task_self(), port);
		return;
	}

	NSNumber* key = [NSNumber numberWithInt:pid];
	LSDAccessibilityServer* server = [[LSDAccessibilityServer alloc] init];
	server->port = port;
	server->pidVersion = trailer->msgh_audit.val[7];
	server->deathSource = source;

	dispatch_source_set_event_handler(source, ^{
		LSDAccessibilityServer* current = [g_accessibilityServers objectForKey:key];
		if (current != nil && current->deathSource == source)
			[g_accessibilityServers removeObjectForKey:key];
	});
	dispatch_source_set_cancel_handler(source, ^{
		mach_port_deallocate(mach_task_self(), port);
	});
	dispatch_resume(source);
	[g_accessibilityServers setObject:server forKey:key];
	[server release];
}

// Whether the process that checked in is still the one with this ID. Its port alone does not tell: a process can hand the
// receive right to another one before it ends.
static BOOL isRunning(pid_t pid, unsigned int pidVersion)
{
	mach_port_t task = MACH_PORT_NULL;
	audit_token_t token;
	mach_msg_type_number_t count = TASK_AUDIT_TOKEN_COUNT;

	if (task_name_for_pid(mach_task_self(), pid, &task) != KERN_SUCCESS)
		return NO;
	kern_return_t kr = task_info(task, TASK_AUDIT_TOKEN, (task_info_t) &token, &count);
	mach_port_deallocate(mach_task_self(), task);
	return kr == KERN_SUCCESS && token.val[7] == pidVersion;
}

static void lookUpAccessibilityServer(pid_t pid, mach_port_t replyPort, mach_msg_id_t msgid)
{
	NSNumber* key = [NSNumber numberWithInt:pid];
	LSDAccessibilityServer* server = [g_accessibilityServers objectForKey:key];
	if (server != nil && !isRunning(pid, server->pidVersion)) {
		[g_accessibilityServers removeObjectForKey:key];
		server = nil;
	}
	NSDictionary* answer = [NSDictionary dictionaryWithObjectsAndKeys:
		[NSNumber numberWithInt:server ? 0 : kErrProcessNotFound], @LSD_KEY_ERR,
		[NSNumber numberWithUnsignedInt:server ? server->pidVersion : 0], @LSD_KEY_PID_VERSION, nil];

	lsdMachReply(replyPort, msgid, (CFDictionaryRef) answer, server ? server->port : MACH_PORT_NULL,
		MACH_MSG_TYPE_COPY_SEND);
}

// --- Requests ---

static void handleRequest(mach_msg_header_t* message)
{
	mach_port_t replyPort = message->msgh_remote_port;
	mach_msg_id_t msgid = message->msgh_id;
	CFDictionaryRef dictionary = NULL;
	mach_port_t port = MACH_PORT_NULL;

	if (msgid != LSD_MACH_MSGID_REQUEST || !lsdMachParse(message, &dictionary, &port)) {
		mach_msg_destroy(message);
		return;
	}

	@autoreleasepool {
		id op = [(NSDictionary*) dictionary objectForKey:@LSD_KEY_OP];
		if (![op isKindOfClass:[NSString class]])
			op = nil; // any process can send any property list
		if ([op isEqualToString:@LSD_OP_AX_CHECKIN] || [op isEqualToString:@LSD_OP_AX_LOOKUP]) {
			if ([op isEqualToString:@LSD_OP_AX_CHECKIN]) {
				checkInAccessibilityServer(message, port);
				if (replyPort != MACH_PORT_NULL)
					mach_port_deallocate(mach_task_self(), replyPort);
			} else {
				if (port != MACH_PORT_NULL)
					mach_port_deallocate(mach_task_self(), port);
				lookUpAccessibilityServer((pid_t) lsdMachGetInt64(dictionary, LSD_KEY_PID), replyPort, msgid);
			}
			CFRelease(dictionary);
			return;
		}
		Boolean isCheckIn = [op isEqualToString:@LSD_OP_AE_CHECKIN];
		Boolean isLookup = [op isEqualToString:@LSD_OP_AE_LOOKUP];
		xpc_object_t request = createXPCDictionary(dictionary);
		xpc_connection_t connection = g_loopback;
		CFRelease(dictionary); // and op with it

		if (isCheckIn) {
			if (port == MACH_PORT_NULL) {
				CFDictionaryRef answer = createErrorDictionary(-50);
				lsdMachReply(replyPort, msgid, answer, MACH_PORT_NULL, 0);
				CFRelease(answer);
				xpc_release(request);
				return;
			}
			// A repeated check-in with the same port replaces the earlier one.
			NSNumber* key = [NSNumber numberWithUnsignedInt:port];
			LSDMachReceiver* old = [g_machReceivers objectForKey:key];
			if (old != nil) {
				// The name has a reference for each message that brought the right: close drops the old one's.
				[old close];
				[g_machReceivers removeObjectForKey:key];
			}
			LSDMachReceiver* receiver = createReceiver(port);
			[g_machReceivers setObject:receiver forKey:key];
			port = MACH_PORT_NULL;

			xpc_object_t endpoint = xpc_endpoint_create(receiver->listener);
			xpc_dictionary_set_value(request, LSD_KEY_ENDPOINT, endpoint);
			xpc_release(endpoint);
			connection = receiver->registration;
		} else if (port != MACH_PORT_NULL) {
			mach_port_deallocate(mach_task_self(), port);
		}

		if (connection == NULL) {
			CFDictionaryRef answer = createErrorDictionary(kErrProcessNotFound);
			lsdMachReply(replyPort, msgid, answer, MACH_PORT_NULL, 0);
			CFRelease(answer);
			xpc_release(request);
			return;
		}
		xpc_connection_send_message_with_reply(connection, request, g_machQueue, ^(xpc_object_t reply) {
			if (xpc_get_type(reply) != XPC_TYPE_DICTIONARY) {
				CFDictionaryRef answer = createErrorDictionary(kErrProcessNotFound);
				lsdMachReply(replyPort, msgid, answer, MACH_PORT_NULL, 0);
				CFRelease(answer);
				return;
			}
			CFDictionaryRef answer = createCFDictionary(reply);
			mach_port_t bridge = MACH_PORT_NULL;
			xpc_object_t endpoint = xpc_dictionary_get_value(reply, LSD_KEY_ENDPOINT);

			if (isLookup && endpoint != NULL && xpc_get_type(endpoint) == XPC_TYPE_ENDPOINT)
				openBridge(endpoint, &bridge);
			lsdMachReply(replyPort, msgid, answer, bridge, MACH_MSG_TYPE_MOVE_SEND);
			CFRelease(answer);
		});
		xpc_release(request);
	}
}

void LSDStartMachListener(void)
{
	if (bootstrap_check_in(bootstrap_port, LSD_MACH_SERVICE_NAME, &g_machService) != KERN_SUCCESS)
		return;

	g_machQueue = dispatch_queue_create("mach transport queue", NULL);
	g_machReceivers = [[NSMutableDictionary alloc] init];
	g_accessibilityServers = [[NSMutableDictionary alloc] init];
	g_loopback = createLoopback();

	dispatch_source_t source = dispatch_source_create(DISPATCH_SOURCE_TYPE_MACH_RECV, g_machService, 0, g_machQueue);
	dispatch_source_set_event_handler(source, ^{
		drainPort(g_machService, ^(mach_msg_header_t* message) {
			handleRequest(message);
		});
	});
	dispatch_resume(source);
}
