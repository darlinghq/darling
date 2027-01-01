/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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
#include "AXTransport.h"
#include "AXUIElementInternal.h"
#include <HIServices/AXServer.h>
#include <HIServices/AXValue.h>
#include <CoreGraphics/CoreGraphics.h>
#include <LaunchServices/LaunchServicesPriv.h>
#include <mach/mach_time.h>
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <stdatomic.h>
#include <unistd.h>

// --- Messages ---

// The message starts in the writer with an empty head
static Boolean beginMessage(AXWriter *writer)
{
	const AXMessage empty = { { 0 } };
	return axWriteBytes(writer, &empty, sizeof empty);
}

static mach_msg_return_t sendMessage(AXWriter *writer, mach_msg_id_t id, UInt32 code, uint64_t token, mach_port_t to,
	mach_msg_type_name_t disposition, mach_port_t replyPort, mach_msg_timeout_t timeout)
{
	const UInt32 length = (UInt32) (writer->length - sizeof(AXMessage)), padding = 0;
	if (!axWriteBytes(writer, &padding, -writer->length & 3))
		return MACH_SEND_TOO_LARGE;
	AXMessage *message = (AXMessage *) writer->bytes;
	message->header.msgh_bits = MACH_MSGH_BITS(disposition, replyPort != MACH_PORT_NULL ? MACH_MSG_TYPE_MAKE_SEND_ONCE : 0);
	message->header.msgh_size = (mach_msg_size_t) writer->length;
	message->header.msgh_remote_port = to;
	message->header.msgh_local_port = replyPort;
	message->header.msgh_id = id;
	message->version = CFSwapInt32HostToLittle(kAXMessageVersion);
	message->code = CFSwapInt32HostToLittle(code);
	message->length = CFSwapInt32HostToLittle(length);
	message->token[0] = CFSwapInt32HostToLittle((UInt32) token);
	message->token[1] = CFSwapInt32HostToLittle((UInt32) (token >> 32));
	const mach_msg_return_t status = mach_msg(&message->header, MACH_SEND_MSG | MACH_SEND_TIMEOUT,
		message->header.msgh_size, 0, MACH_PORT_NULL, timeout, MACH_PORT_NULL);
	if (status == MACH_SEND_TIMED_OUT) {
		// The message comes back with a right of its own for each of the ports
		mach_port_deallocate(mach_task_self(), message->header.msgh_remote_port);
		if (message->header.msgh_local_port != MACH_PORT_NULL)
			mach_port_deallocate(mach_task_self(), message->header.msgh_local_port);
	}
	return status;
}

// In nanoseconds
static uint64_t now(void)
{
	static mach_timebase_info_data_t timebase;
	if (timebase.denom == 0)
		mach_timebase_info(&timebase);
	return timebase.numer == timebase.denom ? mach_absolute_time() :
		(uint64_t) ((double) mach_absolute_time() * timebase.numer / timebase.denom);
}

// Milliseconds until the deadline, at least 0
static mach_msg_timeout_t timeLeft(uint64_t deadline)
{
	const uint64_t time = now();
	if (time >= deadline)
		return 0;
	const uint64_t milliseconds = (deadline - time + 999999) / 1000000;
	return milliseconds < INT32_MAX ? (mach_msg_timeout_t) milliseconds : INT32_MAX;
}

typedef union {
	mach_msg_header_t header;
	UInt8 bytes[2048];
} MessageBuffer;

// Receives into the buffer or, for a longer message, into memory from malloc. NULL if none came in time. One that is too
// long is removed from the port without memory being allocated for it.
static mach_msg_header_t *receiveMessage(mach_port_t port, uint64_t deadline, MessageBuffer *buffer)
{
	const mach_msg_option_t options = MACH_RCV_MSG | MACH_RCV_TIMEOUT |
		MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT);
	mach_msg_header_t *message = &buffer->header;
	mach_msg_return_t status = mach_msg(message, options | MACH_RCV_LARGE, 0, sizeof *buffer, port, timeLeft(deadline),
		MACH_PORT_NULL);
	if (status == MACH_RCV_TOO_LARGE) {
		const mach_msg_size_t size = message->msgh_size + MAX_TRAILER_SIZE;
		if (message->msgh_size > kAXCodecMaxLength || (message = malloc(size)) == NULL) {
			mach_msg(&buffer->header, options, 0, sizeof *buffer, port, 0, MACH_PORT_NULL);
			return NULL;
		}
		status = mach_msg(message, options, 0, size, port, timeLeft(deadline), MACH_PORT_NULL);
	}
	if (status == MACH_MSG_SUCCESS)
		return message;
	if (message != &buffer->header)
		free(message);
	return NULL;
}

// False if it is not a message as sendMessage writes it. The values are still to be read.
static Boolean parseMessage(const mach_msg_header_t *header, mach_msg_id_t id, AXReader *reader, UInt32 *code,
	uint64_t *token)
{
	const AXMessage *message = (const AXMessage *) header;
	if (header->msgh_id != id || (header->msgh_bits & MACH_MSGH_BITS_COMPLEX) || header->msgh_size < sizeof *message ||
			CFSwapInt32LittleToHost(message->version) != kAXMessageVersion)
		return false;
	const UInt32 length = CFSwapInt32LittleToHost(message->length), space = header->msgh_size - sizeof *message;
	if (length > space || space - length > 3)
		return false;
	reader->next = (const UInt8 *) (message + 1);
	reader->end = reader->next + length;
	*code = CFSwapInt32LittleToHost(message->code);
	*token = CFSwapInt32LittleToHost(message->token[0]) | (uint64_t) CFSwapInt32LittleToHost(message->token[1]) << 32;
	return true;
}

// --- The process that answers ---

static _Atomic(const AXServerCallbacks *) providers[4]; // by the two highest bits of their tokens
static Boolean started;
static pthread_mutex_t serverLock = PTHREAD_MUTEX_INITIALIZER; // for changes of both

static const AXServerCallbacks *callbacksFor(uint64_t token)
{
	return atomic_load(&providers[token >> 62]);
}
static UInt32 ownPIDVersion;

// The most attributes in a request for several. Without a limit, one request could have a million values made.
enum { kMaxNames = 256 };

static AXError copyMultipleValues(const AXServerCallbacks *callbacks, uint64_t token, CFArrayRef names,
	Boolean stopOnError, CFTypeRef *result)
{
	if (CFArrayGetCount(names) > kMaxNames)
		return kAXErrorIllegalArgument;
	CFMutableArrayRef values = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	for (CFIndex i = 0; i < CFArrayGetCount(names); i++) {
		CFStringRef name = CFArrayGetValueAtIndex(names, i);
		CFTypeRef value = NULL;
		AXError error = kAXErrorIllegalArgument;
		if (name != NULL && CFGetTypeID(name) == CFStringGetTypeID())
			error = callbacks->copyAttributeValue(token, name, &value);
		if (error == kAXErrorSuccess && value == NULL)
			error = kAXErrorNoValue;
		if (error != kAXErrorSuccess) {
			if (stopOnError) {
				CFRelease(values);
				return error;
			}
			value = AXValueCreate(kAXValueTypeAXError, &error);
		}
		CFArrayAppendValue(values, value);
		CFRelease(value);
	}
	*result = values;
	return kAXErrorSuccess;
}

static Boolean isType(CFTypeRef value, CFTypeID type)
{
	return value != NULL && CFGetTypeID(value) == type;
}

// Answers a request in this process. The name and the argument can be anything.
static AXError perform(AXOperation operation, uint64_t token, CFStringRef name, CFTypeRef argument, CFTypeRef *result)
{
	const AXServerCallbacks *callbacks = callbacksFor(token);
	AXError error, missing = kAXErrorFailure;
	CFIndex count = 0;
	Boolean settable = false;
	CFRange range;
	CGPoint point;

	*result = NULL;
	if (!callbacks)
		return kAXErrorNotImplemented;
	switch (operation) {
		case kAXOperationAttributeNames:
			error = callbacks->copyAttributeNames(token, (CFArrayRef *) result);
			break;
		case kAXOperationParameterizedNames:
			error = callbacks->copyParameterizedAttributeNames(token, (CFArrayRef *) result);
			break;
		case kAXOperationActionNames:
			error = callbacks->copyActionNames(token, (CFArrayRef *) result);
			break;
		case kAXOperationMultipleValues:
		case kAXOperationMultipleValuesStopOnError:
			if (!isType(argument, CFArrayGetTypeID()))
				return kAXErrorIllegalArgument;
			return copyMultipleValues(callbacks, token, argument, operation == kAXOperationMultipleValuesStopOnError, result);
		case kAXOperationElementAtPosition:
			if (!isType(argument, AXValueGetTypeID()) || !AXValueGetValue(argument, kAXValueTypeCGPoint, &point))
				return kAXErrorIllegalArgument;
			// As a float, a large number can be infinite too
			if (!isfinite((float) point.x) || !isfinite((float) point.y))
				return kAXErrorIllegalArgument;
			error = callbacks->copyElementAtPosition(token, point.x, point.y, (AXUIElementRef *) result);
			missing = kAXErrorNoValue;
			break;
		default:
			// The others have a name
			if (!isType(name, CFStringGetTypeID()))
				return kAXErrorIllegalArgument;
			switch (operation) {
				case kAXOperationAttributeValue:
					error = callbacks->copyAttributeValue(token, name, result);
					missing = kAXErrorNoValue;
					break;
				case kAXOperationAttributeValueCount:
					error = callbacks->getAttributeValueCount(token, name, &count);
					if (error == kAXErrorSuccess)
						*result = CFNumberCreate(NULL, kCFNumberCFIndexType, &count);
					break;
				case kAXOperationAttributeValues:
					if (!isType(argument, AXValueGetTypeID()) || !AXValueGetValue(argument, kAXValueTypeCFRange, &range) ||
							range.location < 0 || range.length < 0)
						return kAXErrorIllegalArgument;
					if (range.length > LONG_MAX - range.location)
						range.length = LONG_MAX - range.location;
					error = callbacks->copyAttributeValues(token, name, range.location, range.length, (CFArrayRef *) result);
					missing = kAXErrorNoValue;
					break;
				case kAXOperationIsSettable:
					error = callbacks->isAttributeSettable(token, name, &settable);
					if (error == kAXErrorSuccess)
						*result = CFRetain(settable ? kCFBooleanTrue : kCFBooleanFalse);
					break;
				case kAXOperationSetValue:
					return argument != NULL ? callbacks->setAttributeValue(token, name, argument) : kAXErrorIllegalArgument;
				case kAXOperationParameterizedValue:
					if (argument == NULL)
						return kAXErrorIllegalArgument;
					error = callbacks->copyParameterizedAttributeValue(token, name, argument, result);
					missing = kAXErrorNoValue;
					break;
				case kAXOperationActionDescription:
					error = callbacks->copyActionDescription(token, name, (CFStringRef *) result);
					break;
				case kAXOperationPerformAction:
					return callbacks->performAction(token, name);
				default:
					return kAXErrorCannotComplete;
			}
	}
	if (error != kAXErrorSuccess) {
		*result = NULL;
		return error;
	}
	return *result != NULL ? kAXErrorSuccess : missing;
}

// Values that cannot be sent are errors in their places
static AXError writeValues(AXWriter *writer, CFArrayRef values)
{
	const CFIndex count = CFArrayGetCount(values);
	const UInt32 swapped = CFSwapInt32HostToLittle((UInt32) count);
	if (!axWriteBytes(writer, "a", 1) || !axWriteBytes(writer, &swapped, sizeof swapped))
		return kAXErrorFailure;
	for (CFIndex i = 0; i < count; i++) {
		const size_t start = writer->length;
		if (axWriteValue(writer, CFArrayGetValueAtIndex(values, i)) == kAXErrorSuccess)
			continue;
		writer->length = start;
		const AXError error = kAXErrorFailure;
		AXValueRef value = AXValueCreate(kAXValueTypeAXError, &error);
		const AXError written = axWriteValue(writer, value);
		CFRelease(value);
		if (written != kAXErrorSuccess)
			return kAXErrorFailure;
	}
	return kAXErrorSuccess;
}

Boolean axCanBeListed(CFTypeRef value, size_t length)
{
	AXWriter writer = { NULL, 0, 0, getpid(), ownPIDVersion };
	CFArrayRef list = CFArrayCreate(NULL, &value, 1, &kCFTypeArrayCallBacks);
	if (!list)
		return false;
	const Boolean result = axWriteValue(&writer, list) == kAXErrorSuccess && writer.length <= length;
	CFRelease(list);
	free(writer.bytes);
	return result;
}

static AXError performForSender(AXOperation operation, pid_t pid, UInt32 pidVersion, uint64_t token,
	CFStringRef name, CFTypeRef argument, CFTypeRef *result)
{
	if (operation == kAXOperationObserverAdd && token != 0) {
		// Nobody can observe an element that is gone
		const AXError error = perform(kAXOperationAttributeNames, token, NULL, NULL, result);
		if (*result != NULL)
			CFRelease(*result);
		*result = NULL;
		if (error == kAXErrorInvalidUIElement)
			return error;
	}
	if (operation >= kAXOperationObserverAdd && operation <= kAXOperationObserverClose)
		return axObserverRequest(operation, pid, pidVersion, token, name, argument, result);
	return perform(operation, token, name, argument, result);
}

static void answer(AXOperation operation, pid_t pid, UInt32 pidVersion, uint64_t token, CFStringRef name,
	CFTypeRef argument, mach_port_t replyPort)
{
	AXWriter writer = { NULL, 0, 0, getpid(), ownPIDVersion };
	CFTypeRef result;
	AXError error = performForSender(operation, pid, pidVersion, token, name, argument, &result);

	if (!beginMessage(&writer)) {
		mach_port_deallocate(mach_task_self(), replyPort);
	} else {
		if (error == kAXErrorSuccess) {
			if (operation == kAXOperationMultipleValues)
				error = writeValues(&writer, result);
			else if (axWriteValue(&writer, result) != kAXErrorSuccess)
				error = kAXErrorFailure;
			if (error != kAXErrorSuccess)
				writer.length = sizeof(AXMessage);
		}
		// A message to a send-once right never waits
		if (sendMessage(&writer, kAXMessageReply, (UInt32) error, 0, replyPort, MACH_MSG_TYPE_MOVE_SEND_ONCE,
				MACH_PORT_NULL, 0) != MACH_MSG_SUCCESS)
			mach_port_deallocate(mach_task_self(), replyPort);
	}
	free(writer.bytes);
	if (result != NULL)
		CFRelease(result);
}

typedef struct {
	UInt32 operation;
	uint64_t token;
	CFTypeRef name;
	CFTypeRef argument;
	mach_port_t replyPort;
	pid_t pid;
	UInt32 pidVersion;
} Request;

// Requests are received and read on a thread of their own, so that a long or hostile one does not hold up the main thread.
// The main run loop gets one at a time, between the application's own events. The others stay in the port until it has
// taken this one. A thread rather than libdispatch, which the ppc slice does not have.
static Request waiting;
static Boolean isWaiting;
static pthread_mutex_t waitingLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t waitingTaken = PTHREAD_COND_INITIALIZER;
static CFRunLoopSourceRef requestSource;

// False if it is no request. The name and the argument are to be released in any case.
static Boolean readRequest(const mach_msg_header_t *header, Request *request)
{
	AXReader reader = { NULL, NULL, getpid(), ownPIDVersion };
	// If the client has given up already, the right for the reply arrives as MACH_PORT_DEAD
	return MACH_MSGH_BITS_REMOTE(header->msgh_bits) == MACH_MSG_TYPE_PORT_SEND_ONCE &&
		MACH_PORT_VALID(header->msgh_remote_port) &&
		parseMessage(header, kAXMessageRequest, &reader, &request->operation, &request->token) &&
		(request->name = axReadValue(&reader)) != NULL && (request->argument = axReadValue(&reader)) != NULL &&
		reader.next == reader.end;
}

static void releaseValues(const Request *request)
{
	if (request->name != NULL)
		CFRelease(request->name);
	if (request->argument != NULL)
		CFRelease(request->argument);
}

// On the receiving thread. Waits for a message, and then until the main thread has taken the request.
static void receiveRequest(mach_port_t port)
{
	MessageBuffer buffer;
	// Wakes up once in an hour without a message
	mach_msg_header_t *header = receiveMessage(port, now() + 3600 * UINT64_C(1000000000), &buffer);
	Request request = { 0 };

	if (header == NULL)
		return;
	const mach_msg_audit_trailer_t *trailer =
		(const mach_msg_audit_trailer_t *) ((const UInt8 *) header + round_msg(header->msgh_size));
	if (trailer->msgh_trailer_size >= sizeof(*trailer) && readRequest(header, &request)) {
		request.pid = (pid_t) trailer->msgh_audit.val[5];
		request.pidVersion = trailer->msgh_audit.val[7];
		request.replyPort = header->msgh_remote_port;
		pthread_mutex_lock(&waitingLock);
		waiting = request;
		isWaiting = true;
		CFRunLoopSourceSignal(requestSource);
		CFRunLoopWakeUp(CFRunLoopGetMain());
		while (isWaiting)
			pthread_cond_wait(&waitingTaken, &waitingLock);
		pthread_mutex_unlock(&waitingLock);
	} else {
		mach_msg_destroy(header); // with the right for the reply, which tells the client
		releaseValues(&request);
	}
	if (header != &buffer.header)
		free(header);
}

static void *receiveRequests(void *port)
{
	for (;;)
		receiveRequest((mach_port_t) (uintptr_t) port);
	return NULL;
}

// On the main thread
static void performRequest(void *info)
{
	pthread_mutex_lock(&waitingLock);
	const Request request = waiting;
	isWaiting = false;
	pthread_cond_signal(&waitingTaken);
	pthread_mutex_unlock(&waitingLock);
	mach_port_type_t type;
	// A client that has given up has destroyed its port. Its request must not have an effect any more: the client may have
	// made it again.
	if (mach_port_type(mach_task_self(), request.replyPort, &type) == KERN_SUCCESS && (type & MACH_PORT_TYPE_SEND_ONCE))
		answer(request.operation, request.pid, request.pidVersion, request.token, request.name,
			request.argument == kCFNull ? NULL : request.argument, request.replyPort);
	else
		mach_port_deallocate(mach_task_self(), request.replyPort);
	releaseValues(&request);
}

static AXError startServer(const AXServerCallbacks *callbacks, _Atomic(const AXServerCallbacks *) *slot)
{
	if (!callbacks)
		return kAXErrorIllegalArgument;
	pthread_mutex_lock(&serverLock);
	if (atomic_load(slot))
	{
		pthread_mutex_unlock(&serverLock);
		return kAXErrorIllegalArgument;
	}
	if (started)
	{
		atomic_store(slot, callbacks);
		pthread_mutex_unlock(&serverLock);
		return kAXErrorSuccess;
	}
	audit_token_t token;
	mach_msg_type_number_t count = TASK_AUDIT_TOKEN_COUNT;
	mach_port_t port;
	AXError error = kAXErrorFailure;

	if (task_info(mach_task_self(), TASK_AUDIT_TOKEN, (task_info_t) &token, &count) == KERN_SUCCESS &&
			mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port) == KERN_SUCCESS)
	{
		CFRunLoopSourceContext context = { .perform = performRequest };
		requestSource = CFRunLoopSourceCreate(NULL, 0, &context);
		if (requestSource)
		{
			ownPIDVersion = token.val[7];
			CFRunLoopAddSource(CFRunLoopGetMain(), requestSource, kCFRunLoopCommonModes);
			pthread_t thread;
			// Before the thread: a request must not find no one to answer it
			atomic_store(slot, callbacks);
			if (pthread_create(&thread, NULL, receiveRequests, (void *) (uintptr_t) port) == 0)
			{
				pthread_detach(thread);
				_LSCheckInAccessibilityPort(port);
				started = true;
				error = kAXErrorSuccess;
			}
			else
			{
				atomic_store(slot, NULL);
				CFRunLoopSourceInvalidate(requestSource);
				CFRelease(requestSource);
			}
		}
		if (error != kAXErrorSuccess)
			mach_port_mod_refs(mach_task_self(), port, MACH_PORT_RIGHT_RECEIVE, -1);
	}
	pthread_mutex_unlock(&serverLock);
	return error;
}

AXError AXServerStart(const AXServerCallbacks *callbacks)
{
	return startServer(callbacks, &providers[0]);
}

AXError AXServerStartAlternate(const AXServerCallbacks *callbacks, AXServerToken tokenBit)
{
	if (tokenBit != kAXServerAlternateTokenBit && tokenBit != kAXServerSecondAlternateTokenBit)
		return kAXErrorIllegalArgument;
	return startServer(callbacks, &providers[tokenBit >> 62]);
}

AXUIElementRef AXServerCreateElement(AXServerToken token)
{
	return axElementCreate(getpid(), ownPIDVersion, token);
}

Boolean AXServerGetToken(AXUIElementRef element, AXServerToken *token)
{
	if (!isType(element, AXUIElementGetTypeID()) || element->systemWide || element->pid != getpid() ||
			(element->token != 0 && element->pidVersion != ownPIDVersion))
		return false;
	*token = element->token;
	return true;
}

// --- The client ---

// QUIRK: a request to a process that does not answer fails after 1.5 seconds if no timeout was set.
// The default is not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2), requests to a stopped process.
// Test: accessibility_requests, "a stopped process"
static const double kDefaultTimeout = 1.5;

// The port of a process that answers requests
typedef struct {
	mach_port_t port;
	UInt32 pidVersion;
	int users; // the table is one
} Server;

static pthread_mutex_t serversLock = PTHREAD_MUTEX_INITIALIZER;
static CFMutableDictionaryRef servers; // by process ID

// With the lock
static void releaseServer(Server *server)
{
	if (server != NULL && --server->users == 0) {
		mach_port_deallocate(mach_task_self(), server->port);
		free(server);
	}
}

// NULL if the process does not answer requests. known: one that was found before will do.
static Server *copyServer(pid_t pid, Boolean known, uint64_t deadline)
{
	const void *key = (const void *) (intptr_t) pid;
	Server *server = NULL;
	mach_port_t port;
	UInt32 pidVersion;

	if (known) {
		pthread_mutex_lock(&serversLock);
		if (servers != NULL && (server = (Server *) CFDictionaryGetValue(servers, key)) != NULL)
			server->users++;
		pthread_mutex_unlock(&serversLock);
		if (server != NULL)
			return server;
	}
	if (_LSCopyAccessibilityPort(pid, timeLeft(deadline) / 1000.0, &port, &pidVersion) == noErr) {
		server = malloc(sizeof *server);
		*server = (Server) { port, pidVersion, 2 };
	}
	pthread_mutex_lock(&serversLock);
	if (servers == NULL)
		servers = CFDictionaryCreateMutable(NULL, 0, NULL, NULL);
	releaseServer((Server *) CFDictionaryGetValue(servers, key));
	if (server != NULL)
		CFDictionarySetValue(servers, key, server);
	else
		CFDictionaryRemoveValue(servers, key);
	pthread_mutex_unlock(&serversLock);
	return server;
}

// The next request looks the port up again. The process may have another port by now, or have ended and left this one to a
// process that keeps it.
static void forgetServer(pid_t pid, Server *server)
{
	const void *key = (const void *) (intptr_t) pid;
	pthread_mutex_lock(&serversLock);
	if (CFDictionaryGetValue(servers, key) == server) {
		CFDictionaryRemoveValue(servers, key);
		releaseServer(server);
	}
	pthread_mutex_unlock(&serversLock);
}

static Boolean isResult(AXOperation operation, CFTypeRef argument, CFTypeRef result)
{
	CFIndex count;
	switch (operation) {
		case kAXOperationAttributeNames:
		case kAXOperationParameterizedNames:
		case kAXOperationActionNames:
			if (!isType(result, CFArrayGetTypeID()))
				return false;
			for (CFIndex i = 0; i < CFArrayGetCount(result); i++)
				if (!isType(CFArrayGetValueAtIndex(result, i), CFStringGetTypeID()))
					return false;
			return true;
		case kAXOperationObserverRead:
		case kAXOperationAttributeValues:
			return isType(result, CFArrayGetTypeID());
		case kAXOperationMultipleValues:
		case kAXOperationMultipleValuesStopOnError:
			return isType(result, CFArrayGetTypeID()) && CFArrayGetCount(result) == CFArrayGetCount(argument);
		case kAXOperationAttributeValueCount:
			return isType(result, CFNumberGetTypeID()) && !CFNumberIsFloatType(result) &&
				CFNumberGetValue(result, kCFNumberCFIndexType, &count) && count >= 0;
		case kAXOperationIsSettable:
			return isType(result, CFBooleanGetTypeID());
		case kAXOperationActionDescription:
			return isType(result, CFStringGetTypeID());
		case kAXOperationElementAtPosition:
			return isType(result, AXUIElementGetTypeID());
		case kAXOperationSetValue:
		case kAXOperationPerformAction:
		case kAXOperationObserverAdd:
		case kAXOperationObserverRemove:
		case kAXOperationObserverClose:
			return result == kCFNull;
		default:
			return true;
	}
}

// *answered: the process that was asked has sent this, whatever it says
static AXError readReply(const mach_msg_header_t *header, const Server *server, pid_t pid, AXOperation operation,
	CFTypeRef argument, CFTypeRef *result, Boolean *answered)
{
	const mach_msg_audit_trailer_t *trailer =
		(const mach_msg_audit_trailer_t *) ((const UInt8 *) header + round_msg(header->msgh_size));
	AXReader reader = { NULL, NULL, pid, server->pidVersion };
	UInt32 code;
	uint64_t token;

	// The process that got the request could have passed on the right for the reply
	if (trailer->msgh_trailer_size < sizeof *trailer || (pid_t) trailer->msgh_audit.val[5] != pid ||
			trailer->msgh_audit.val[7] != server->pidVersion ||
			!parseMessage(header, kAXMessageReply, &reader, &code, &token))
		return kAXErrorCannotComplete;
	*answered = true;
	const AXError error = (AXError) code;
	if (error != kAXErrorSuccess)
		return error <= kAXErrorFailure && error >= kAXErrorNotEnoughPrecision ? error : kAXErrorCannotComplete;

	CFTypeRef value = axReadValue(&reader);
	if (value == NULL)
		return kAXErrorCannotComplete;
	if (reader.next != reader.end || !isResult(operation, argument, value)) {
		CFRelease(value);
		return kAXErrorCannotComplete;
	}
	if (operation == kAXOperationSetValue || operation == kAXOperationPerformAction ||
		operation == kAXOperationObserverAdd || operation == kAXOperationObserverRemove ||
		operation == kAXOperationObserverClose) {
		CFRelease(value);
		value = NULL;
	}
	*result = value;
	return kAXErrorSuccess;
}

// A reply port is used again only after its message has arrived. Otherwise it is destroyed: a late reply cannot be taken
// for that to another request then, and the process sees that the request has been given up.
static mach_port_t spareReplyPort; // with serversLock

static mach_port_t takeReplyPort(void)
{
	pthread_mutex_lock(&serversLock);
	mach_port_t port = spareReplyPort;
	spareReplyPort = MACH_PORT_NULL;
	pthread_mutex_unlock(&serversLock);
	if (port == MACH_PORT_NULL && mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port) != KERN_SUCCESS)
		return MACH_PORT_NULL;
	return port;
}

static void giveReplyPort(mach_port_t port, Boolean clean)
{
	if (clean) {
		pthread_mutex_lock(&serversLock);
		const mach_port_t other = spareReplyPort;
		spareReplyPort = port;
		pthread_mutex_unlock(&serversLock);
		port = other;
	}
	if (port != MACH_PORT_NULL)
		mach_port_mod_refs(mach_task_self(), port, MACH_PORT_RIGHT_RECEIVE, -1);
}

// Waits for the reply
static AXError receiveReply(mach_port_t replyPort, uint64_t deadline, const Server *server, pid_t pid,
	AXOperation operation, CFTypeRef argument, CFTypeRef *result, Boolean *arrived, Boolean *answered)
{
	MessageBuffer buffer;
	mach_msg_header_t *message = receiveMessage(replyPort, deadline, &buffer);
	if (message == NULL)
		return kAXErrorCannotComplete;
	*arrived = true;
	// If the process ends, this is the notification that the right for the reply is gone
	const AXError error = readReply(message, server, pid, operation, argument, result, answered);
	mach_msg_destroy(message);
	if (message != &buffer.header)
		free(message);
	return error;
}

AXError axRequest(AXUIElementRef element, AXOperation operation, CFStringRef name, CFTypeRef argument, CFTypeRef *result)
{
	*result = NULL;
	if (CFGetTypeID(element) != AXUIElementGetTypeID() || (!element->systemWide && element->pid <= 0))
		return kAXErrorInvalidUIElement;
	const pid_t pid = element->pid;
	if (element->systemWide)
		return kAXErrorCannotComplete;
	if (pid == getpid()) {
		AXServerToken token;
		// QUIRK: a request to the own process is answered on the thread that makes it, even if the main thread is busy.
		// Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2).
		// Test: accessibility_server, "the own process on another thread"
		return AXServerGetToken(element, &token) ? performForSender(operation, pid, ownPIDVersion, token, name, argument, result) :
			kAXErrorInvalidUIElement;
	}

	const double timeout = element->timeout > 0 ? element->timeout : axGlobalTimeout > 0 ? axGlobalTimeout : kDefaultTimeout;
	const uint64_t deadline = now() + (uint64_t) ((timeout < INT32_MAX / 1000 ? timeout : INT32_MAX / 1000) * 1e9);
	AXError error = kAXErrorCannotComplete;
	// The second time the port is looked up again: the process can have ended, and another one have its ID
	for (int attempt = 0; attempt < 2; attempt++) {
		Server *server = copyServer(pid, attempt == 0, deadline);
		if (server == NULL)
			return kAXErrorCannotComplete;
		mach_msg_return_t status = MACH_SEND_INVALID_DEST;
		if (element->token != 0 && element->pidVersion != server->pidVersion) {
			error = kAXErrorInvalidUIElement;
		} else {
			AXWriter writer = { NULL, 0, 0, pid, server->pidVersion };
			mach_port_t replyPort = MACH_PORT_NULL;
			Boolean arrived = false, answered = false;
			error = beginMessage(&writer) ? axWriteValue(&writer, name) : kAXErrorFailure;
			if (error == kAXErrorSuccess)
				error = axWriteValue(&writer, argument);
			if (error == kAXErrorSuccess) {
				error = kAXErrorCannotComplete;
				if ((replyPort = takeReplyPort()) != MACH_PORT_NULL)
					status = sendMessage(&writer, kAXMessageRequest, operation, element->token, server->port,
						MACH_MSG_TYPE_COPY_SEND, replyPort, timeLeft(deadline));
				else
					status = KERN_RESOURCE_SHORTAGE;
			} else {
				status = KERN_INVALID_ARGUMENT;
			}
			free(writer.bytes);
			if (status == MACH_MSG_SUCCESS)
				error = receiveReply(replyPort, deadline, server, pid, operation, argument, result, &arrived, &answered);
			if (replyPort != MACH_PORT_NULL)
				giveReplyPort(replyPort, arrived);
			if (!answered)
				forgetServer(pid, server);
		}
		pthread_mutex_lock(&serversLock);
		releaseServer(server);
		pthread_mutex_unlock(&serversLock);
		if (status != MACH_SEND_INVALID_DEST)
			break;
	}
	return error;
}
