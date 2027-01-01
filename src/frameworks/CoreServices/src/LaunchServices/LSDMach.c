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

// The messages of the Mach transport of the launchservicesd protocol; see LSDMachProtocol.h.
// Built into each of its users (launchservicesd, and AE and LaunchServices where they use this transport).

#include "LSDMachProtocol.h"
#include <servers/bootstrap.h>
#include <bootstrap_priv.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
	mach_msg_header_t header;
	mach_msg_body_t body;
	mach_msg_port_descriptor_t port;
	uint8_t length[4];
} LSDMachHead;

static mach_msg_header_t* buildMessage(mach_msg_id_t msgid, CFDictionaryRef dictionary, mach_port_t port,
	mach_msg_type_name_t disposition, mach_msg_size_t* outSize)
{
	CFDataRef plist = NULL;
	if (dictionary != NULL)
		plist = CFPropertyListCreateData(NULL, dictionary, kCFPropertyListBinaryFormat_v1_0, 0, NULL);
	CFIndex length = plist ? CFDataGetLength(plist) : 0;
	if (length > LSD_MACH_MAX_PAYLOAD) {
		CFRelease(plist);
		return NULL;
	}

	mach_msg_size_t size = (mach_msg_size_t) ((sizeof(LSDMachHead) + length + 3) & ~(size_t) 3);
	LSDMachHead* head = calloc(1, size);
	if (head == NULL) {
		if (plist)
			CFRelease(plist);
		return NULL;
	}
	head->header.msgh_bits = MACH_MSGH_BITS_COMPLEX;
	head->header.msgh_size = size;
	head->header.msgh_id = msgid;
	head->body.msgh_descriptor_count = 1;
	head->port.name = port;
	head->port.disposition = port != MACH_PORT_NULL ? disposition : MACH_MSG_TYPE_COPY_SEND;
	head->port.type = MACH_MSG_PORT_DESCRIPTOR;
	for (int i = 0; i < 4; i++)
		head->length[i] = (uint8_t) ((uint32_t) length >> (8 * i));
	if (plist) {
		memcpy(head + 1, CFDataGetBytePtr(plist), length);
		CFRelease(plist);
	}
	*outSize = size;
	return &head->header;
}

Boolean lsdMachParse(const mach_msg_header_t* message, CFDictionaryRef* outDictionary, mach_port_t* outPort)
{
	*outDictionary = NULL;
	if (outPort)
		*outPort = MACH_PORT_NULL;
	if (!(message->msgh_bits & MACH_MSGH_BITS_COMPLEX) || message->msgh_size < sizeof(LSDMachHead))
		return false;

	const LSDMachHead* head = (const LSDMachHead*) message;
	if (head->body.msgh_descriptor_count != 1 || head->port.type != MACH_MSG_PORT_DESCRIPTOR ||
			head->port.disposition != MACH_MSG_TYPE_PORT_SEND)
		return false;
	uint32_t length = 0;
	for (int i = 0; i < 4; i++)
		length |= (uint32_t) head->length[i] << (8 * i);
	if (length > message->msgh_size - sizeof(LSDMachHead))
		return false;

	if (length > 0) {
		CFDataRef data = CFDataCreateWithBytesNoCopy(NULL, (const UInt8*) (head + 1), length, kCFAllocatorNull);
		CFPropertyListRef plist = data ? CFPropertyListCreateWithData(NULL, data, kCFPropertyListImmutable, NULL, NULL) : NULL;
		if (data)
			CFRelease(data);
		if (plist == NULL || CFGetTypeID(plist) != CFDictionaryGetTypeID()) {
			if (plist)
				CFRelease(plist);
			return false;
		}
		*outDictionary = (CFDictionaryRef) plist;
	} else {
		*outDictionary = CFDictionaryCreate(NULL, NULL, NULL, 0, &kCFTypeDictionaryKeyCallBacks,
			&kCFTypeDictionaryValueCallBacks);
	}
	if (outPort)
		*outPort = head->port.name;
	return true;
}

kern_return_t lsdMachReply(mach_port_t replyPort, mach_msg_id_t requestID, CFDictionaryRef dictionary,
	mach_port_t port, mach_msg_type_name_t disposition)
{
	if (replyPort == MACH_PORT_NULL)
		return KERN_INVALID_ARGUMENT;
	mach_msg_size_t size;
	mach_msg_header_t* message = buildMessage(requestID + LSD_MACH_MSGID_REPLY_OFFSET, dictionary, port, disposition,
		&size);
	if (message == NULL) {
		mach_port_deallocate(mach_task_self(), replyPort);
		return KERN_RESOURCE_SHORTAGE;
	}
	message->msgh_bits |= MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0);
	message->msgh_remote_port = replyPort;
	// The rights of a message that could not be sent are not destroyed: mach_msg_destroy would read the header's
	// dispositions as those of a received message.
	kern_return_t kr = mach_msg(message, MACH_SEND_MSG | MACH_SEND_TIMEOUT, size, 0, MACH_PORT_NULL, 1000,
		MACH_PORT_NULL);
	free(message);
	return kr;
}

CFDictionaryRef lsdMachCall(mach_port_t dest, mach_msg_id_t msgid, CFDictionaryRef dictionary, mach_port_t port,
	mach_msg_type_name_t disposition, int64_t timeoutMs, mach_port_t* outPort)
{
	if (outPort)
		*outPort = MACH_PORT_NULL;
	if (dest == MACH_PORT_NULL)
		return NULL;

	mach_msg_size_t size;
	mach_msg_header_t* message = buildMessage(msgid, dictionary, port, disposition, &size);
	if (message == NULL)
		return NULL;

	// A reply port of its own for every call: a reply that comes after the timeout cannot be taken for the
	// reply of a later call.
	mach_port_t replyPort = MACH_PORT_NULL;
	if (timeoutMs > 0 && mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &replyPort) != KERN_SUCCESS) {
		free(message);
		return NULL;
	}
	mach_msg_timeout_t timeout = timeoutMs > 0x7fffffff ? 0x7fffffff : (mach_msg_timeout_t) (timeoutMs > 0 ? timeoutMs : 1000);
	message->msgh_bits |= MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, replyPort != MACH_PORT_NULL ? MACH_MSG_TYPE_MAKE_SEND_ONCE : 0);
	message->msgh_remote_port = dest;
	message->msgh_local_port = replyPort;

	kern_return_t kr = mach_msg(message, MACH_SEND_MSG | MACH_SEND_TIMEOUT, size, 0, MACH_PORT_NULL, timeout,
		MACH_PORT_NULL);
	free(message);

	CFDictionaryRef answer = NULL;
	if (kr == MACH_MSG_SUCCESS && replyPort != MACH_PORT_NULL) {
		mach_msg_size_t capacity = 4096;
		mach_msg_header_t* buffer = malloc(capacity);
		while (buffer != NULL) {
			kr = mach_msg(buffer, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_LARGE, 0, capacity, replyPort, timeout,
				MACH_PORT_NULL);
			if (kr != MACH_RCV_TOO_LARGE)
				break;
			capacity = buffer->msgh_size + MAX_TRAILER_SIZE;
			free(buffer);
			buffer = malloc(capacity);
		}
		if (buffer != NULL && kr == MACH_MSG_SUCCESS) {
			mach_port_t received = MACH_PORT_NULL;
			if (buffer->msgh_id == msgid + LSD_MACH_MSGID_REPLY_OFFSET && lsdMachParse(buffer, &answer, &received)) {
				if (outPort)
					*outPort = received;
				else if (received != MACH_PORT_NULL)
					mach_port_deallocate(mach_task_self(), received);
			} else {
				mach_msg_destroy(buffer);
			}
		}
		free(buffer);
	}
	if (replyPort != MACH_PORT_NULL)
		mach_port_mod_refs(mach_task_self(), replyPort, MACH_PORT_RIGHT_RECEIVE, -1);
	return answer;
}

static mach_port_t g_servicePort;
static pthread_once_t g_serviceOnce = PTHREAD_ONCE_INIT;

static void lookUpService(void)
{
	const char* name = getenv(LSD_MACH_SERVICE_NAME_OVERRIDE_ENV);
	if (bootstrap_look_up2(bootstrap_port, name ? name : LSD_MACH_SERVICE_NAME, &g_servicePort, 0,
			name ? 0 : BOOTSTRAP_PRIVILEGED_SERVER | BOOTSTRAP_STRICT_LOOKUP) != KERN_SUCCESS)
		g_servicePort = MACH_PORT_NULL;
}

mach_port_t lsdMachServicePort(void)
{
	pthread_once(&g_serviceOnce, lookUpService);
	return g_servicePort;
}

static CFStringRef createKey(const char* key)
{
	return CFStringCreateWithCString(NULL, key, kCFStringEncodingUTF8);
}

static void setValue(CFMutableDictionaryRef dictionary, const char* key, CFTypeRef value)
{
	CFStringRef cfKey = createKey(key);
	if (cfKey != NULL && value != NULL)
		CFDictionarySetValue(dictionary, cfKey, value);
	if (cfKey)
		CFRelease(cfKey);
	if (value)
		CFRelease(value);
}

static CFTypeRef getValue(CFDictionaryRef dictionary, const char* key, CFTypeID type)
{
	CFStringRef cfKey = createKey(key);
	CFTypeRef value = cfKey && dictionary ? CFDictionaryGetValue(dictionary, cfKey) : NULL;
	if (cfKey)
		CFRelease(cfKey);
	return value != NULL && CFGetTypeID(value) == type ? value : NULL;
}

void lsdMachSetString(CFMutableDictionaryRef dictionary, const char* key, const char* value)
{
	setValue(dictionary, key, CFStringCreateWithCString(NULL, value, kCFStringEncodingUTF8));
}

void lsdMachSetInt64(CFMutableDictionaryRef dictionary, const char* key, int64_t value)
{
	setValue(dictionary, key, CFNumberCreate(NULL, kCFNumberSInt64Type, &value));
}

void lsdMachSetData(CFMutableDictionaryRef dictionary, const char* key, const void* bytes, size_t length)
{
	setValue(dictionary, key, CFDataCreate(NULL, bytes, (CFIndex) length));
}

int64_t lsdMachGetInt64(CFDictionaryRef dictionary, const char* key)
{
	int64_t value = 0;
	CFNumberRef number = getValue(dictionary, key, CFNumberGetTypeID());
	if (number == NULL || !CFNumberGetValue(number, kCFNumberSInt64Type, &value))
		return 0;
	return value;
}

CFDataRef lsdMachGetData(CFDictionaryRef dictionary, const char* key)
{
	return getValue(dictionary, key, CFDataGetTypeID());
}

Boolean lsdMachGetString(CFDictionaryRef dictionary, const char* key, char* buffer, size_t size)
{
	CFStringRef string = getValue(dictionary, key, CFStringGetTypeID());
	return string != NULL && CFStringGetCString(string, buffer, (CFIndex) size, kCFStringEncodingUTF8);
}
