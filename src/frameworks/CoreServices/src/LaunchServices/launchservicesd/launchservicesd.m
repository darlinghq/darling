/*
This file is part of Darling.

Copyright (C) 2020 Lubos Dolezel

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

#include <xpc/xpc.h>
#include <xpc/launchd.h>
#include <dispatch/dispatch.h>
#include "LSBundle.h"
#include <Foundation/Foundation.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <sys/stat.h>
#include <AE/AE.h>
#include "../LSDProtocol.h"
#include "LSDMachListener.h"

static void connectionCallback(xpc_connection_t connection);
static void handleMessage(xpc_connection_t connection, xpc_object_t msg);

dispatch_queue_t g_serverQueue;

@class AEReceiver, AEPendingLookup;
// Both are only touched on g_serverQueue. Newest check-ins are last.
static NSMutableArray<AEReceiver*>* g_receivers;
static NSMutableArray<AEPendingLookup*>* g_pendingLookups;
static NSMutableDictionary* g_runningApplications; // owned by g_serverQueue
// Events queued for processes that have not checked in yet (pid -> array of QueuedEvent).
static NSMutableDictionary* g_queuedEvents;

int main(int argc, const char** argv)
{
	if (argc > 1) {
		if (argc != 3 || strcmp(argv[1], "--register") != 0) {
			fprintf(stderr, "usage: %s [--register BUNDLE]\n", argv[0]);
			return 2;
		}
		@autoreleasepool {
			BOOL success = [LSBundle registerBundleAtPath:[NSString stringWithUTF8String:argv[2]]];
			if (!success) fprintf(stderr, "launchservicesd: registration failed: %s\n", argv[2]);
			return success ? 0 : 1;
		}
	}
	g_serverQueue = dispatch_queue_create("service queue", NULL);
	g_receivers = [[NSMutableArray alloc] init];
	g_pendingLookups = [[NSMutableArray alloc] init];
	g_runningApplications = [[NSMutableDictionary alloc] init];
	g_queuedEvents = [[NSMutableDictionary alloc] init];
	
	dispatch_sync(g_serverQueue, ^{
		// Queue changes that occur during the initial scan.
		[LSBundle watchForBundles];
		[LSBundle scanForBundles];
	});

	// xpc_main(connectionCallback);
	// Our xpc_main() isn't done yet, so we do this manually

	xpc_connection_t listener = xpc_connection_create_mach_service("com.apple.coreservices.launchservicesd",
		g_serverQueue, XPC_CONNECTION_MACH_SERVICE_LISTENER);

	xpc_connection_set_event_handler(listener, ^(xpc_object_t peer) {
		if (xpc_get_type(peer) == XPC_TYPE_CONNECTION)
			connectionCallback((xpc_connection_t) peer);
	});
	xpc_connection_resume(listener);

	// Clients without XPC (the ppc slice) use the same operations over plain Mach messages.
	LSDStartMachListener();

	dispatch_main();
	return 0;
}

static void connectionCallback(xpc_connection_t connection)
{
	pid_t pid = xpc_connection_get_pid(connection);
	xpc_connection_set_event_handler(connection, ^(xpc_object_t msg) {
		// The receiver and lookup tables belong to the service queue.
		xpc_retain(msg);
		dispatch_async(g_serverQueue, ^{
			handleMessage(connection, msg);
			xpc_release(msg);
		});
	});
	xpc_connection_resume(connection);
}

// OSStatus values used in replies.
enum {
	kErrFileNotFound = -43,
	kErrProcessNotFound = -600,
	kErrNotAnApplication = -10811,
	kErrUnknown = -10810,
	kErrParameter = -50,
};

@interface RunningApplication : NSObject
{
@public
	unsigned int pidVersion;
	xpc_connection_t owner;
}
@end

@implementation RunningApplication
- (void)dealloc
{
	if (owner) xpc_release(owner);
	[super dealloc];
}
@end

static void handleASNRequest(xpc_connection_t connection, xpc_object_t request, bool checkIn)
{
	@autoreleasepool {
		audit_token_t token = {0};
		if (checkIn) {
			// The message's Mach trailer supplies identity, not the request payload.
			xpc_dictionary_get_audit_token(request, &token);
		} else {
			size_t length = 0;
			const void* bytes = xpc_dictionary_get_data(request, LSD_KEY_AUDIT_TOKEN, &length);
			if (bytes && length == sizeof(token))
				memcpy(&token, bytes, sizeof(token));
		}

		pid_t pid = (pid_t)token.val[5];
		int result = kErrProcessNotFound;
		if (pid > 0) {
			NSNumber* key = [NSNumber numberWithInt:pid];
			if (checkIn) {
				RunningApplication* application = [[RunningApplication alloc] init];
				application->pidVersion = token.val[7];
				application->owner = (xpc_connection_t)xpc_retain(connection);
				[g_runningApplications setObject:application forKey:key];
				[application release];
				result = 0;
			} else {
				RunningApplication* application = [g_runningApplications objectForKey:key];
				if (application && application->pidVersion == token.val[7] &&
				    (kill(pid, 0) == 0 || errno == EPERM))
					result = 0;
			}
		}

		xpc_object_t reply = xpc_dictionary_create_reply(request);
		if (reply) {
			xpc_dictionary_set_int64(reply, LSD_KEY_ERR, result);
			if (result == 0)
				xpc_dictionary_set_int64(reply, LSD_KEY_PID, pid);
			xpc_connection_send_message(connection, reply);
			xpc_release(reply);
		}
	}
}

static void dropRunningApplicationsOf(xpc_connection_t connection)
{
	@autoreleasepool {
		for (NSNumber* key in [g_runningApplications allKeys]) {
			RunningApplication* application = [g_runningApplications objectForKey:key];
			if (application->owner == connection)
				[g_runningApplications removeObjectForKey:key];
		}
	}
}

// A process that checked in to receive Apple events.
@interface AEReceiver : NSObject
{
@public
	pid_t pid;
	NSString* bundleID;
	xpc_connection_t owner; // the connection the check-in came over
	xpc_object_t endpoint;
	audit_token_t token; // of the check-in message
	int initialEvents; // 0: none yet, 1: waiting out the grace period, 2: the first events went out
}
@end

@implementation AEReceiver
- (void)dealloc
{
	[bundleID release];
	if (owner) xpc_release(owner);
	if (endpoint) xpc_release(endpoint);
	[super dealloc];
}
@end

// A lookup for a pid that has not checked in yet.
@interface AEPendingLookup : NSObject
{
@public
	pid_t pid;
	xpc_object_t request;
	xpc_connection_t connection;
	dispatch_time_t deadline;
}
- (void)poll;
@end

static AEReceiver* findReceiver(pid_t pid, const char* bundleID)
{
	for (AEReceiver* r in [g_receivers reverseObjectEnumerator])
	{
		if (pid > 0)
		{
			if (r->pid == pid)
				return r;
		}
		else if (bundleID != NULL && r->bundleID != nil && strcasecmp([r->bundleID UTF8String], bundleID) == 0)
		{
			// A receiver whose process is gone is not a candidate.
			if (kill(r->pid, 0) == 0 || errno == EPERM)
				return r;
		}
	}
	return nil;
}

static void sendLookupReply(xpc_object_t request, xpc_connection_t connection, AEReceiver* receiver, int err)
{
	xpc_object_t reply = xpc_dictionary_create_reply(request);
	if (reply == NULL)
		return;
	xpc_dictionary_set_int64(reply, LSD_KEY_ERR, receiver ? 0 : err);
	if (receiver)
	{
		xpc_dictionary_set_int64(reply, LSD_KEY_PID, receiver->pid);
		xpc_dictionary_set_value(reply, LSD_KEY_ENDPOINT, receiver->endpoint);
	}
	xpc_connection_send_message(connection, reply);
	xpc_release(reply);
}

@implementation AEPendingLookup
- (void)dealloc
{
	if (request) xpc_release(request);
	if (connection) xpc_release(connection);
	[super dealloc];
}

- (void)poll
{
	AEReceiver* receiver = findReceiver(pid, NULL);
	BOOL alive = kill(pid, 0) == 0 || errno == EPERM;

	if (receiver || !alive || dispatch_time(DISPATCH_TIME_NOW, 0) >= deadline)
	{
		sendLookupReply(request, connection, receiver, kErrProcessNotFound);
		[g_pendingLookups removeObject:self];
		return;
	}
	// A check-in resolves the lookup at once; the poll only notices a process that exited.
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 250 * NSEC_PER_MSEC), g_serverQueue, ^{
		if ([g_pendingLookups containsObject:self])
			[self poll];
	});
}
@end

// An event queued for a process that is starting.
@interface QueuedEvent : NSObject
{
@public
	NSData* data;
	AEEventID eventID;
	audit_token_t sender; // from the Mach trailer of the message it came in
}
@end

@implementation QueuedEvent
- (void)dealloc
{
	[data release];
	[super dealloc];
}
@end

// How long a process that checked in with nothing queued is held back in case the launch that
// started it is about to queue its events.
#define INITIAL_EVENT_GRACE_MS 300

// Sends the events to the receiver one after the other, each once the previous was answered.
static void sendEventChain(xpc_connection_t connection, NSArray* events, NSUInteger index)
{
	if (index >= [events count])
	{
		xpc_connection_cancel(connection);
		xpc_release(connection);
		return;
	}

	QueuedEvent* event = [events objectAtIndex:index];
	xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);

	xpc_dictionary_set_data(message, LSD_KEY_EVENT, [event->data bytes], [event->data length]);
	// A message from this process itself is one that LSDMachListener passed on: its trailer does not name the sender
	pid_t sender = (pid_t) event->sender.val[5];
	xpc_dictionary_set_data(message, LSD_KEY_AUDIT_TOKEN, &event->sender,
		sender > 0 && sender != getpid() ? sizeof(event->sender) : 0);
	[events retain];
	xpc_connection_send_message_with_reply(connection, message, g_serverQueue, ^(xpc_object_t reply) {
		sendEventChain(connection, events, index + 1);
		[events release];
	});
	xpc_release(message);
}

static void deliverEvents(AEReceiver* receiver, NSArray* events)
{
	if ([events count] == 0)
		return;

	xpc_connection_t connection = xpc_connection_create_from_endpoint((xpc_endpoint_t) receiver->endpoint);

	if (connection == NULL)
		return;
	xpc_connection_set_event_handler(connection, ^(xpc_object_t e) {});
	xpc_connection_resume(connection);
	sendEventChain(connection, events, 0);
}

// As on macOS (observed on 26.7.3), the sender of the open-application event of a plain launch is the application itself.
static QueuedEvent* openApplicationEvent(AEReceiver* receiver)
{
	AppleEvent event;
	QueuedEvent* queued = nil;

	if (AECreateAppleEvent(kCoreEventClass, kAEOpenApplication, NULL, kAutoGenerateReturnID, kAnyTransactionID, &event) != noErr)
		return nil;

	Size size = 0;
	AEFlattenDesc(&event, NULL, 0, &size);
	if (size > 0)
	{
		void* flat = malloc(size);

		if (flat != NULL && AEFlattenDesc(&event, flat, size, &size) == noErr)
		{
			queued = [[[QueuedEvent alloc] init] autorelease];
			queued->data = [[NSData alloc] initWithBytes:flat length:size];
			queued->eventID = kAEOpenApplication;
			queued->sender = receiver->token;
		}
		free(flat);
	}
	AEDisposeDesc(&event);
	return queued;
}

// Delivers the first event(s) of a process: what its launch queued, with open-application first
// unless the launch is about to open or print documents or open a URL, or its initial event opens or
// reopens the application (on macOS 26 an application launched with one of these gets it alone).
static void sendInitialEvents(AEReceiver* receiver)
{
	receiver->initialEvents = 2;
	NSNumber* key = [NSNumber numberWithInt:receiver->pid];
	NSMutableArray* events = [[[g_queuedEvents objectForKey:key] retain] autorelease];

	[g_queuedEvents removeObjectForKey:key];
	if (events == nil)
		events = [NSMutableArray array];

	QueuedEvent* first = [events firstObject];
	if (first == nil || (first->eventID != kAEOpenDocuments && first->eventID != kAEPrintDocuments &&
			first->eventID != kAEGetURL && first->eventID != kAEReopenApplication && first->eventID != kAEOpenApplication))
	{
		QueuedEvent* open = openApplicationEvent(receiver);

		if (open != nil)
			[events insertObject:open atIndex:0];
	}
	deliverEvents(receiver, events);
}

static void scheduleInitialEvents(AEReceiver* receiver)
{
	pid_t pid = receiver->pid;

	if ([g_queuedEvents objectForKey:[NSNumber numberWithInt:pid]] != nil)
	{
		sendInitialEvents(receiver);
		return;
	}
	receiver->initialEvents = 1;
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, INITIAL_EVENT_GRACE_MS * NSEC_PER_MSEC), g_serverQueue, ^{
		AEReceiver* current = findReceiver(pid, NULL);

		if (current != nil && current->initialEvents == 1)
			sendInitialEvents(current);
	});
}

static void dropReceiversOf(xpc_connection_t connection)
{
	for (AEReceiver* r in [[g_receivers copy] autorelease])
		if (r->owner == connection)
			[g_receivers removeObject:r];
}

// LSRegisterURL accepts a directory whose name ends in .app or .service (in any case) and answers
// kLSNotAnApplicationErr for every other item, whatever it holds: a directory with a valid application
// Info.plist but another name, a framework or plug-in bundle, a plain directory.
// Observed on macOS 26.7.3 and 10.14.4 with LSRegisterURL on temporary directories (see tests/src/launchservices_register_url.m).
static BOOL hasApplicationExtension(const char* path)
{
	const char* name = strrchr(path, '/');
	const char* dot;

	name = name ? name + 1 : path;
	dot = strrchr(name, '.');
	return dot != NULL && (strcasecmp(dot, ".app") == 0 || strcasecmp(dot, ".service") == 0);
}

static void handleRegister(xpc_connection_t connection, xpc_object_t msg)
{
	const char* path = xpc_dictionary_get_string(msg, LSD_KEY_PATH);
	int err = 0;
	struct stat st;

	if (path == NULL || path[0] == 0)
		err = kErrParameter;
	else if (stat(path, &st) != 0)
		err = kErrFileNotFound;
	else if (S_ISREG(st.st_mode))
	{
		// A single-file application of the classic system is registered too
		@autoreleasepool {
			if (![LSBundle registerClassicApplicationAtPath:[NSString stringWithUTF8String:path]])
				err = kErrNotAnApplication;
		}
	}
	else if (!S_ISDIR(st.st_mode) || !hasApplicationExtension(path))
		err = kErrNotAnApplication;
	else
	{
		// A directory named like an application that holds no valid bundle (no Info.plist, no identifier) is
		// accepted as well: nothing is registered, and the result is noErr as on macOS.
		@autoreleasepool {
			[LSBundle registerBundleAtPath:[NSString stringWithUTF8String:path]];
		}
	}

	xpc_object_t reply = xpc_dictionary_create_reply(msg);
	xpc_dictionary_set_int64(reply, LSD_KEY_ERR, err);
	xpc_connection_send_message(connection, reply);
	xpc_release(reply);
}

static void handleAECheckIn(xpc_connection_t connection, xpc_object_t msg)
{
	int64_t pid = xpc_dictionary_get_int64(msg, LSD_KEY_PID);
	const char* bundleID = xpc_dictionary_get_string(msg, LSD_KEY_BUNDLE_ID);
	xpc_object_t endpoint = xpc_dictionary_get_value(msg, LSD_KEY_ENDPOINT);
	int err = 0;

	if (pid <= 0 || endpoint == NULL || xpc_get_type(endpoint) != XPC_TYPE_ENDPOINT)
		err = kErrParameter;
	else
	{
		AEReceiver* r = [[[AEReceiver alloc] init] autorelease];
		r->pid = (pid_t) pid;
		r->bundleID = bundleID ? [[NSString stringWithUTF8String:bundleID] retain] : nil;
		r->owner = (xpc_connection_t) xpc_retain(connection);
		r->endpoint = xpc_retain(endpoint);
		xpc_dictionary_get_audit_token(msg, &r->token);

		// A process checks in once; a repeat replaces the earlier entry.
		for (AEReceiver* old in [[g_receivers copy] autorelease])
			if (old->pid == r->pid)
				[g_receivers removeObject:old];
		[g_receivers addObject:r];

		for (AEPendingLookup* p in [[g_pendingLookups copy] autorelease])
			if (p->pid == r->pid)
				[p poll];
		scheduleInitialEvents(r);
	}

	xpc_object_t reply = xpc_dictionary_create_reply(msg);
	xpc_dictionary_set_int64(reply, LSD_KEY_ERR, err);
	xpc_connection_send_message(connection, reply);
	xpc_release(reply);
}

static void handleAEQueue(xpc_connection_t connection, xpc_object_t msg)
{
	int64_t pid = xpc_dictionary_get_int64(msg, LSD_KEY_PID);
	size_t length = 0;
	const void* data = xpc_dictionary_get_data(msg, LSD_KEY_EVENT, &length);
	int err = 0;

	if (pid <= 0 || data == NULL || length == 0)
		err = kErrParameter;
	else
	{
		QueuedEvent* event = [[[QueuedEvent alloc] init] autorelease];
		AEReceiver* receiver = findReceiver((pid_t) pid, NULL);

		event->data = [[NSData alloc] initWithBytes:data length:length];
		event->eventID = (AEEventID) xpc_dictionary_get_int64(msg, LSD_KEY_EVENT_ID);
		xpc_dictionary_get_audit_token(msg, &event->sender);

		NSNumber* key = [NSNumber numberWithInt:(int) pid];
		NSMutableArray* list = [g_queuedEvents objectForKey:key];

		if (list == nil)
		{
			list = [NSMutableArray array];
			[g_queuedEvents setObject:list forKey:key];
		}
		[list addObject:event];

		// A process still waiting out the grace period gets its first events now; one that has had
		// them gets this event on its own.
		if (receiver != nil)
		{
			if (receiver->initialEvents == 1)
				sendInitialEvents(receiver);
			else if (receiver->initialEvents == 2)
			{
				[g_queuedEvents removeObjectForKey:key];
				deliverEvents(receiver, list);
			}
		}
	}

	xpc_object_t reply = xpc_dictionary_create_reply(msg);
	xpc_dictionary_set_int64(reply, LSD_KEY_ERR, err);
	xpc_connection_send_message(connection, reply);
	xpc_release(reply);
}

static void handleAELookup(xpc_connection_t connection, xpc_object_t msg)
{
	int64_t pid = xpc_dictionary_get_int64(msg, LSD_KEY_PID);
	const char* bundleID = xpc_dictionary_get_string(msg, LSD_KEY_BUNDLE_ID);
	int64_t waitMs = xpc_dictionary_get_int64(msg, LSD_KEY_WAIT_MS);

	if (pid <= 0 && bundleID == NULL)
	{
		sendLookupReply(msg, connection, nil, kErrParameter);
		return;
	}

	AEReceiver* receiver = findReceiver((pid_t) pid, bundleID);
	if (receiver || pid <= 0 || waitMs <= 0)
	{
		sendLookupReply(msg, connection, receiver, kErrProcessNotFound);
		return;
	}

	AEPendingLookup* p = [[[AEPendingLookup alloc] init] autorelease];
	p->pid = (pid_t) pid;
	p->request = xpc_retain(msg);
	p->connection = (xpc_connection_t) xpc_retain(connection);
	p->deadline = dispatch_time(DISPATCH_TIME_NOW, waitMs * NSEC_PER_MSEC);
	[g_pendingLookups addObject:p];
	[p poll];
}

static void handleDesktopSnapshot(xpc_connection_t connection, xpc_object_t msg)
{
	xpc_object_t reply = xpc_dictionary_create_reply(msg);
	if (!reply)
		return;
	@autoreleasepool {
		NSArray* records = [LSBundle desktopApplicationRegistrations];
		CFDataRef data = records ? CFPropertyListCreateData(NULL, (CFPropertyListRef) records,
			kCFPropertyListBinaryFormat_v1_0, 0, NULL) : NULL;
		if (data && CFDataGetLength(data) <= LSD_DESKTOP_MAX_BYTES)
			xpc_dictionary_set_data(reply, LSD_KEY_DESKTOP_RECORDS, CFDataGetBytePtr(data), CFDataGetLength(data));
		else
			xpc_dictionary_set_int64(reply, LSD_KEY_ERR, kErrUnknown);
		if (data)
			CFRelease(data);
	}
	xpc_connection_send_message(connection, reply);
	xpc_release(reply);
}

static void handleMessage(xpc_connection_t connection, xpc_object_t msg)
{
	xpc_type_t type = xpc_get_type(msg);

	if (type == XPC_TYPE_ERROR)
	{
		// The client went away (or the connection broke): its Apple event endpoint is gone with it.
		dropReceiversOf(connection);
		dropRunningApplicationsOf(connection);
		return;
	}

	if (type == XPC_TYPE_DICTIONARY)
	{
		const char* op = xpc_dictionary_get_string(msg, LSD_KEY_OP);

		if (op != NULL && strcmp(op, LSD_OP_REGISTER) == 0)
			handleRegister(connection, msg);
		else if (op != NULL && strcmp(op, LSD_OP_DESKTOP_SNAPSHOT) == 0)
			handleDesktopSnapshot(connection, msg);
		else if (op != NULL && strcmp(op, LSD_OP_ASN_CHECKIN) == 0)
			handleASNRequest(connection, msg, true);
		else if (op != NULL && strcmp(op, LSD_OP_ASN_LOOKUP) == 0)
			handleASNRequest(connection, msg, false);
		else if (op != NULL && strcmp(op, LSD_OP_AE_CHECKIN) == 0)
			handleAECheckIn(connection, msg);
		else if (op != NULL && strcmp(op, LSD_OP_AE_QUEUE) == 0)
			handleAEQueue(connection, msg);
		else if (op != NULL && strcmp(op, LSD_OP_AE_LOOKUP) == 0)
			handleAELookup(connection, msg);
		else
		{
			xpc_object_t reply = xpc_dictionary_create_reply(msg);

			xpc_connection_send_message(connection, reply);
		}
	}
}
