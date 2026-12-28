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

static const AXServerCallbacks *serverCallbacks;
static UInt32 ownPIDVersion;

// The most attributes in a request for several. Without a limit, one request could have a million values made.
enum { kMaxNames = 256 };

static AXError copyMultipleValues(uint64_t token, CFArrayRef names, Boolean stopOnError, CFTypeRef *result)
{
	if (CFArrayGetCount(names) > kMaxNames)
		return kAXErrorIllegalArgument;
	CFMutableArrayRef values = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	for (CFIndex i = 0; i < CFArrayGetCount(names); i++) {
		CFStringRef name = CFArrayGetValueAtIndex(names, i);
		CFTypeRef value = NULL;
		AXError error = kAXErrorIllegalArgument;
		if (name != NULL && CFGetTypeID(name) == CFStringGetTypeID())
			error = serverCallbacks->copyAttributeValue(token, name, &value);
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
	const AXServerCallbacks *callbacks = serverCallbacks;
	AXError error, missing = kAXErrorFailure;
	CFIndex count = 0;
	Boolean settable = false;
	CFRange range;
	CGPoint point;

	*result = NULL;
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
			return copyMultipleValues(token, argument, operation == kAXOperationMultipleValuesStopOnError, result);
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

static void answer(AXOperation operation, uint64_t token, CFStringRef name, CFTypeRef argument, mach_port_t replyPort)
{
	AXWriter writer = { NULL, 0, 0, getpid(), ownPIDVersion };
	CFTypeRef result;
	AXError error = perform(operation, token, name, argument, &result);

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
	if (readRequest(header, &request)) {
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
		answer(request.operation, request.token, request.name, request.argument == kCFNull ? NULL : request.argument,
			request.replyPort);
	else
		mach_port_deallocate(mach_task_self(), request.replyPort);
	releaseValues(&request);
}

AXError AXServerStart(const AXServerCallbacks *callbacks)
{
	audit_token_t token;
	mach_msg_type_number_t count = TASK_AUDIT_TOKEN_COUNT;

	if (callbacks == NULL || serverCallbacks != NULL)
		return kAXErrorIllegalArgument;
	if (task_info(mach_task_self(), TASK_AUDIT_TOKEN, (task_info_t) &token, &count) != KERN_SUCCESS)
		return kAXErrorFailure;
	mach_port_t port;
	if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port) != KERN_SUCCESS)
		return kAXErrorFailure;
	CFRunLoopSourceContext context = { .perform = performRequest };
	requestSource = CFRunLoopSourceCreate(NULL, 0, &context);
	ownPIDVersion = token.val[7];
	serverCallbacks = callbacks;
	CFRunLoopAddSource(CFRunLoopGetMain(), requestSource, kCFRunLoopCommonModes);
	pthread_t thread;
	if (pthread_create(&thread, NULL, receiveRequests, (void *) (uintptr_t) port) != 0) {
		CFRunLoopSourceInvalidate(requestSource);
		CFRelease(requestSource);
		serverCallbacks = NULL;
		mach_port_mod_refs(mach_task_self(), port, MACH_PORT_RIGHT_RECEIVE, -1);
		return kAXErrorFailure;
	}
	pthread_detach(thread);
	_LSCheckInAccessibilityPort(port);
	return kAXErrorSuccess;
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

AXError axRequest(AXUIElementRef element, AXOperation operation, CFStringRef name, CFTypeRef argument, CFTypeRef *result)
{
	AXServerToken token;
	*result = NULL;
	if (CFGetTypeID(element) != AXUIElementGetTypeID() || (!element->systemWide && element->pid <= 0))
		return kAXErrorInvalidUIElement;
	// Nothing is sent to other processes yet
	if (element->systemWide || element->pid != getpid())
		return kAXErrorCannotComplete;
	if (serverCallbacks == NULL)
		return kAXErrorNotImplemented;
	// QUIRK: a request to the own process is answered on the thread that makes it, even if the main thread is busy.
	// Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2).
	// Test: accessibility_server, "the own process on another thread"
	return AXServerGetToken(element, &token) ? perform(operation, token, name, argument, result) :
		kAXErrorInvalidUIElement;
}
