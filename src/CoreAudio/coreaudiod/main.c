/*
 This file is part of Darling.

 Copyright (C) 2027 Lê Đình Quốc Hưng (@bobbyshop-vui)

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

// The messages of the service. PROTOCOL.md describes them and how they were found.
#include "coreaudiod.h"
#include <errno.h>
#include <mach/notify.h>
#include <servers/bootstrap.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SERVICE_NAME "com.apple.audio.audiohald"

// The requests that are known. Each reply has the ID of its request + 100
enum {
	kGetObjectInfo = 1010002,
	kCreateIOContext = 1010003,
	kCreateAggregateDevice = 1010005,
	kDestroyAggregateDevice = 1010006,
	kSetIOContextPort = 1010010,
	kStopIOContext = 1010012,
	kHasProperty = 1010013,
	kIsPropertySettable = 1010014,
	kGetData = 1010015,
	kGetWord = 1010016,
	kGetWords = 1010019,
	kGetWordsWithQualifier = 1010020,
	kGetString = 1010021,
	kGetDouble = 1010025,
	kGetDoubles = 1010026,
	kGetPropertyList = 1010027,
	kSetData = 1010029,
	kSetWord = 1010030,
	kAddListener = 1010035,
	kSetWords = 1010046,
	kGetWorkgroupPort = 1010059,
	kStartIOContext = 1010063,
	kOpen = 1010071,
	kReplyOffset = 100,
};

// From xnu's sys/work_interval.h
enum {
	kWorkIntervalJoinable = 0x1,
	kWorkIntervalGroup = 0x2,
	kWorkIntervalUnrestricted = 0x4,
	kWorkIntervalCoreAudio = 0x1 << 28,
};

#pragma pack(push, 4)
typedef struct {
	mach_msg_header_t header;
	NDR_record_t ndr;
	AudioObjectID object;
} ObjectRequest;

typedef struct {
	mach_msg_header_t header;
	NDR_record_t ndr;
	AudioObjectID object;
	AudioObjectPropertyAddress address;
} PropertyRequest;

typedef struct {
	PropertyRequest property;
	UInt32 value;
} SetWordRequest;

// A property with memory: its qualifier, or the values to set
typedef struct {
	mach_msg_header_t header;
	mach_msg_body_t body;
	mach_msg_ool_descriptor_t memory;
	NDR_record_t ndr;
	AudioObjectID object;
	AudioObjectPropertyAddress address;
	UInt32 count;
} PropertyMemoryRequest;

typedef struct {
	mach_msg_header_t header;
	mach_msg_body_t body;
	mach_msg_ool_descriptor_t qualifier;
	mach_msg_ool_descriptor_t data;
	NDR_record_t ndr;
	AudioObjectID object;
	AudioObjectPropertyAddress address;
	UInt32 qualifierSize;
	UInt32 dataSize;
} SetDataRequest;

typedef struct {
	mach_msg_header_t header;
	mach_msg_body_t body;
	mach_msg_ool_descriptor_t memory;
	NDR_record_t ndr;
	UInt32 size;
} DescriptionRequest;

typedef struct {
	mach_msg_header_t header;
	mach_msg_body_t body;
	mach_msg_port_descriptor_t port;
	NDR_record_t ndr;
	AudioObjectID object;
} PortRequest;

typedef struct {
	mach_msg_header_t header;
	mach_msg_body_t body;
	mach_msg_port_descriptor_t port;
	mach_msg_ool_descriptor_t bundle;
	NDR_record_t ndr;
	UInt32 words[6];
} OpenRequest;
#pragma pack(pop)

typedef union {
	mach_msg_header_t header;
	ObjectRequest object;
	PropertyRequest property;
	SetWordRequest setWord;
	PropertyMemoryRequest propertyMemory;
	SetDataRequest setData;
	DescriptionRequest description;
	PortRequest port;
	OpenRequest open;
	mach_dead_name_notification_t deadName;
	unsigned char bytes[1024];
} Request;

// A reply that is being put together
typedef struct {
	mach_msg_header_t header;
	unsigned char rest[256];
	size_t used;
} Reply;

// A process that has opened the service, known by the port that it gave
typedef struct Client {
	struct Client* next;
	mach_port_t port;
	pid_t pid;
} Client;

static Client* firstClient;
static mach_port_t servicePort;
static bool isDebugging;

// Prints a line if COREAUDIOD_DEBUG is set; Example (#bybylang): fn debug(text) { if env("COREAUDIOD_DEBUG") { eprint(text) } }
void debug(const char* format, ...)
{
	if (!isDebugging)
		return;
	va_list arguments;
	va_start(arguments, format);
	vfprintf(stderr, format, arguments);
	va_end(arguments);
}

// A selector or an error as text; Example (#bybylang): fn text_of(v) { chars(v >> 24, v >> 16, v >> 8, v) }
static const char* text_of(UInt32 value)
{
	static char texts[4][5];
	static unsigned next;
	char* text = texts[next++ % 4];
	for (int i = 0; i < 4; i++) {
		unsigned char c = value >> (24 - 8 * i);
		text[i] = c >= ' ' && c < 127 ? c : '.';
	}
	return text;
}

// Adds bytes to a reply; Example (#bybylang): fn put(r, b) { r.bytes += b }
static void put(Reply* reply, const void* bytes, size_t size)
{
	memcpy(reply->rest + reply->used, bytes, size);
	reply->used += size;
}

// Adds a 32-bit number to a reply; Example (#bybylang): fn put_word(r, v) { put(r, bytes(v)) }
static void put_word(Reply* reply, UInt32 value)
{
	put(reply, &value, sizeof(value));
}

// The usual start of a reply without descriptors: the result; Example (#bybylang): fn reply_result(r, e) { put(r, NDR); put_word(r, e) }
static void reply_result(Reply* reply, OSStatus status)
{
	put(reply, &NDR_record, sizeof(NDR_record));
	put_word(reply, status);
}

// A reply with memory and the number of its elements; Example (#bybylang): fn reply_memory(r, data, size, count) { put(r, [Memory(data, size)], NDR, count) }
static void reply_memory(Reply* reply, const void* data, UInt32 size, UInt32 count)
{
	mach_msg_ool_descriptor_t memory = { .address = (void*)data, .size = size, .copy = MACH_MSG_PHYSICAL_COPY, .type = MACH_MSG_OOL_DESCRIPTOR };
	reply->header.msgh_bits |= MACH_MSGH_BITS_COMPLEX;
	put_word(reply, 1);
	put(reply, &memory, sizeof(memory));
	put(reply, &NDR_record, sizeof(NDR_record));
	put_word(reply, count);
}

// Adds a port descriptor to a reply; Example (#bybylang): fn put_port(r, p, how) { put(r, Port(p, how)) }
static void put_port(Reply* reply, mach_port_t port, mach_msg_type_name_t disposition)
{
	mach_msg_port_descriptor_t descriptor = { .name = port, .disposition = disposition, .type = MACH_MSG_PORT_DESCRIPTOR };
	reply->header.msgh_bits |= MACH_MSGH_BITS_COMPLEX;
	put(reply, &descriptor, sizeof(descriptor));
}

// Whether a request is a whole message of a kind: its size and its descriptors; Example (#bybylang): fn is_valid(q, size, kinds) { q.size >= size and [d.type for d in q.descriptors] == kinds }
static bool is_valid(const Request* request, size_t size, unsigned count, const mach_msg_descriptor_type_t* types)
{
	bool isComplex = request->header.msgh_bits & MACH_MSGH_BITS_COMPLEX;
	if (request->header.msgh_size < size || isComplex != (count != 0))
		return false;
	if (!count)
		return true;
	if (request->propertyMemory.body.msgh_descriptor_count != count)
		return false;

	// the two kinds of descriptors have different sizes; Example (#bybylang): at += d.type == PORT ? 12 : 16
	const unsigned char* at = (const unsigned char*)(&request->propertyMemory.body + 1);
	for (unsigned i = 0; i < count; i++) {
		if (((const mach_msg_type_descriptor_t*)at)->type != types[i])
			return false;
		at += types[i] == MACH_MSG_PORT_DESCRIPTOR ? sizeof(mach_msg_port_descriptor_t) : sizeof(mach_msg_ool_descriptor_t);
	}
	return true;
}

static const mach_msg_descriptor_type_t kOneMemory[] = { MACH_MSG_OOL_DESCRIPTOR };
static const mach_msg_descriptor_type_t kTwoMemories[] = { MACH_MSG_OOL_DESCRIPTOR, MACH_MSG_OOL_DESCRIPTOR };
static const mach_msg_descriptor_type_t kOnePort[] = { MACH_MSG_PORT_DESCRIPTOR };
static const mach_msg_descriptor_type_t kPortAndMemory[] = { MACH_MSG_PORT_DESCRIPTOR, MACH_MSG_OOL_DESCRIPTOR };

// Reads a dictionary from the memory of a request; Example (#bybylang): fn dictionary_of(m) { p = plist(m); p is Dictionary ? p : nil }
static CFDictionaryRef copy_dictionary(const mach_msg_ool_descriptor_t* memory)
{
	CFDataRef data = CFDataCreateWithBytesNoCopy(NULL, memory->address, memory->size, kCFAllocatorNull);
	if (!data)
		return NULL;
	CFPropertyListRef list = CFPropertyListCreateWithData(NULL, data, kCFPropertyListImmutable, NULL, NULL);
	CFRelease(data);
	if (list && CFGetTypeID(list) != CFDictionaryGetTypeID()) {
		CFRelease(list);
		return NULL;
	}
	return list;
}

// Notes a client and asks to be told when it is gone; Example (#bybylang): fn open_client(port, pid) { clients.push(port, pid); notify_when_dead(port) }
static OSStatus open_client(mach_port_t port, pid_t pid)
{
	Client* client = calloc(1, sizeof(*client));
	if (!client)
		return kAudioHardwareUnspecifiedError;
	client->port = port;
	client->pid = pid;
	client->next = firstClient;
	firstClient = client;

	mach_port_t previous = MACH_PORT_NULL;
	kern_return_t result = mach_port_request_notification(mach_task_self(), port, MACH_NOTIFY_DEAD_NAME, 1, servicePort,
		MACH_MSG_TYPE_MAKE_SEND_ONCE, &previous);
	if (result)
		debug("no notification for client %d: %x\n", pid, result);
	if (previous)
		mach_port_deallocate(mach_task_self(), previous);
	return kAudioHardwareNoError;
}

// Forgets a client whose port is dead, and its objects; Example (#bybylang): fn close_client(port) { c = clients.remove(port); objects_remove_of_client(c.pid) }
static void close_client(mach_port_t port)
{
	for (Client** link = &firstClient; *link; link = &(*link)->next) {
		Client* client = *link;
		if (client->port != port)
			continue;
		debug("client %d is gone\n", client->pid);
		*link = client->next;
		objects_remove_of_client(client->pid);

		// one right for the port itself, one that came with the notification; Example (#bybylang): release(port, 2)
		mach_port_mod_refs(mach_task_self(), port, MACH_PORT_RIGHT_DEAD_NAME, -2);
		free(client);
		return;
	}
}

// Answers with a string as UTF-16; Example (#bybylang): fn reply_string(r, s) { reply_memory(r, utf16(s), 2 * len(s), len(s)) }
static void reply_string(Reply* reply, CFStringRef string, unsigned char* data)
{
	CFIndex length = string ? CFStringGetLength(string) : 0;
	if (length > kMaxReplyData / (CFIndex)sizeof(UniChar))
		length = kMaxReplyData / sizeof(UniChar);
	if (string)
		CFStringGetCharacters(string, CFRangeMake(0, length), (UniChar*)data);
	reply_memory(reply, data, (UInt32)(length * sizeof(UniChar)), (UInt32)length);
}

// Answers with a property list; Example (#bybylang): fn reply_plist(r, v) { b = bytes(plist(v)); reply_memory(r, b, len(b), len(b)) }
static OSStatus reply_property_list(Reply* reply, CFPropertyListRef list, unsigned char* data)
{
	CFDataRef bytes = CFPropertyListCreateData(NULL, list, kCFPropertyListBinaryFormat_v1_0, 0, NULL);
	if (!bytes)
		return kAudioHardwareUnspecifiedError;
	CFIndex length = CFDataGetLength(bytes);
	if (length <= kMaxReplyData) {
		memcpy(data, CFDataGetBytePtr(bytes), length);
		reply_memory(reply, data, (UInt32)length, (UInt32)length);
	}
	CFRelease(bytes);
	return length <= kMaxReplyData ? kAudioHardwareNoError : kAudioHardwareBadPropertySizeError;
}

// The description of a new I/O context, which the client hands back to create it: only the device; Example (#bybylang): fn context_description(device) { { "device": device } }
static CFDictionaryRef create_context_description(AudioObjectID device)
{
	CFTypeRef key = CFSTR("device");
	CFTypeRef number = CFNumberCreate(NULL, kCFNumberSInt32Type, &device);
	CFDictionaryRef description = CFDictionaryCreate(NULL, &key, &number, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFRelease(number);
	return description;
}

// Makes the I/O context that a description asks for; Example (#bybylang): fn create_context(d, pid) { object_add(CONTEXT, d["device"], pid, d).id }
static OSStatus create_context(CFDictionaryRef description, pid_t pid, AudioObjectID* id)
{
	SInt32 device = 0;
	CFTypeRef number = CFDictionaryGetValue(description, CFSTR("device"));
	if (!number || CFGetTypeID(number) != CFNumberGetTypeID() || !CFNumberGetValue(number, kCFNumberSInt32Type, &device))
		return kAudioHardwareIllegalOperationError;
	Object* context = object_add(kObjectIOContext, device, pid, CFRetain(description));
	if (!context)
		return kAudioHardwareUnspecifiedError;
	*id = context->id;
	return kAudioHardwareNoError;
}

// The I/O context with an ID if it belongs to a client; Example (#bybylang): fn context_of(id, pid) { o = object_find(id); o is CONTEXT and o.client == pid ? o : nil }
static Object* find_context(AudioObjectID id, pid_t pid)
{
	Object* object = object_find(id);
	return object && object->kind == kObjectIOContext && object->client == pid ? object : NULL;
}

// Handles a request and puts its reply together; Example (#bybylang): fn handle(q, pid) { match q.id { HAS => property_exists(q), GET_WORD => property_get(q), START => engine_start(q), _ => MIG_BAD_ID } }
static OSStatus handle(Request* request, pid_t pid, Reply* reply)
{
	static unsigned char data[kMaxReplyData] __attribute__((aligned(4096)));
	const PropertyRequest* property = &request->property;
	const PropertyMemoryRequest* memory = &request->propertyMemory;
	UInt32 size = sizeof(data);
	OSStatus status;

#define CHECK(type, count, types) do { if (!is_valid(request, sizeof(type), count, types)) return MIG_BAD_ARGUMENTS; } while (0)
	// a request for one kind of value cannot be used for a property of another kind; Example (#bybylang): if value_kind(a.selector) != kind { return ILLEGAL }
#define CHECK_KIND(address, kind) do { if (property_value_kind((address).mSelector) != (kind)) return kAudioHardwareIllegalOperationError; } while (0)
	switch (request->header.msgh_id) {
	case kOpen:
		CHECK(OpenRequest, 2, kPortAndMemory);
		status = open_client(request->open.port.name, pid);
		if (!status) {
			request->open.port.name = MACH_PORT_NULL;
			reply_result(reply, 0);
		}
		return status;

	case kGetObjectInfo: {
		CHECK(ObjectRequest, 0, NULL);
		AudioObjectPropertyAddress address = { kAudioObjectPropertyClass, kAudioObjectPropertyScopeGlobal, 0 };
		UInt32 class = 0, baseClass = 0;
		size = sizeof(class);
		if (property_get(pid, request->object.object, &address, 0, NULL, &size, &class))
			return kAudioHardwareBadObjectError;
		address.mSelector = kAudioObjectPropertyBaseClass;
		size = sizeof(baseClass);
		if (property_get(pid, request->object.object, &address, 0, NULL, &size, &baseClass) || !baseClass)
			baseClass = kAudioObjectClassID;

		// the port for messages about this object; all of them may come here; Example (#bybylang): put(r, [Port(service)], NDR, class, base)
		put_word(reply, 1);
		put_port(reply, servicePort, MACH_MSG_TYPE_MAKE_SEND);
		put(reply, &NDR_record, sizeof(NDR_record));
		put_word(reply, class);
		put_word(reply, baseClass);
		return 0;
	}

	case kHasProperty:
		CHECK(PropertyRequest, 0, NULL);
		reply_result(reply, 0);
		put_word(reply, property_exists(pid, property->object, &property->address));
		return 0;

	case kIsPropertySettable: {
		CHECK(PropertyRequest, 0, NULL);
		bool settable = false;
		status = property_settable(pid, property->object, &property->address, &settable);
		if (!status) {
			reply_result(reply, 0);
			put_word(reply, settable);
		}
		return status;
	}

	case kGetWord:
	case kGetDouble: {
		CHECK(PropertyRequest, 0, NULL);
		CHECK_KIND(property->address, kValuePlain);
		UInt32 wanted = request->header.msgh_id == kGetWord ? sizeof(UInt32) : sizeof(Float64);
		size = wanted;
		status = property_get(pid, property->object, &property->address, 0, NULL, &size, data);
		if (!status && size != wanted)
			status = kAudioHardwareBadPropertySizeError;
		if (!status) {
			reply_result(reply, 0);
			put(reply, data, size);
		}
		return status;
	}

	case kGetWords:
	case kGetDoubles:
		CHECK(PropertyRequest, 0, NULL);
		CHECK_KIND(property->address, kValuePlain);
		status = property_get(pid, property->object, &property->address, 0, NULL, &size, data);
		if (!status)
			reply_memory(reply, data, size, size / (UInt32)(request->header.msgh_id == kGetWords ? sizeof(UInt32) : sizeof(Float64)));
		return status;

	case kGetWordsWithQualifier:
	case kGetData:
		CHECK(PropertyMemoryRequest, 1, kOneMemory);
		CHECK_KIND(memory->address, kValuePlain);
		status = property_get(pid, memory->object, &memory->address, memory->memory.size, memory->memory.address, &size, data);
		if (!status)
			reply_memory(reply, data, size, request->header.msgh_id == kGetData ? size : size / (UInt32)sizeof(UInt32));
		return status;

	case kGetString: {
		CHECK(PropertyRequest, 0, NULL);
		CHECK_KIND(property->address, kValueString);
		CFStringRef string = NULL;
		size = sizeof(string);
		status = property_get(pid, property->object, &property->address, 0, NULL, &size, &string);
		if (!status)
			reply_string(reply, string, data);
		if (!status && string)
			CFRelease(string);
		return status;
	}

	case kGetPropertyList: {
		CHECK(PropertyRequest, 0, NULL);
		CHECK_KIND(property->address, kValueList);
		CFPropertyListRef list = NULL;
		status = 0;
		if (property->address.mSelector == kIOContextDescription) {
			list = create_context_description(property->object);
		} else {
			size = sizeof(list);
			status = property_get(pid, property->object, &property->address, 0, NULL, &size, &list);
		}
		if (!status)
			status = list ? reply_property_list(reply, list, data) : kAudioHardwareUnknownPropertyError;
		if (list)
			CFRelease(list);
		return status;
	}

	case kSetWord:
		CHECK(SetWordRequest, 0, NULL);
		CHECK_KIND(property->address, kValuePlain);
		status = property_set(pid, property->object, &property->address, 0, NULL, sizeof(UInt32), &request->setWord.value);
		if (!status)
			reply_result(reply, 0);
		return status;

	case kSetWords:
		CHECK(PropertyMemoryRequest, 1, kOneMemory);
		CHECK_KIND(memory->address, kValuePlain);
		status = property_set(pid, memory->object, &memory->address, 0, NULL, memory->memory.size, memory->memory.address);
		if (!status)
			reply_result(reply, 0);
		return status;

	case kSetData: {
		CHECK(SetDataRequest, 2, kTwoMemories);
		const SetDataRequest* set = &request->setData;
		CHECK_KIND(set->address, kValuePlain);
		status = property_set(pid, set->object, &set->address, set->qualifier.size, set->qualifier.address, set->data.size, set->data.address);
		if (!status)
			reply_result(reply, 0);
		return status;
	}

	case kCreateAggregateDevice:
	case kCreateIOContext: {
		CHECK(DescriptionRequest, 1, kOneMemory);
		AudioObjectID id = 0;
		CFDictionaryRef description = copy_dictionary(&request->description.memory);
		if (!description)
			return kAudioHardwareIllegalOperationError;
		if (request->header.msgh_id == kCreateIOContext) {
			status = create_context(description, pid, &id);
			CFRelease(description);
		} else {
			Object* aggregate = aggregate_create(description, pid);
			status = aggregate ? 0 : kAudioHardwareUnspecifiedError;
			id = aggregate ? aggregate->id : 0;
		}
		if (!status) {
			reply_result(reply, 0);
			put_word(reply, id);
		}
		return status;
	}

	case kDestroyAggregateDevice: {
		// has no reply, and a client may only destroy its own; Example (#bybylang): if find(q.object).client == pid { object_remove(q.object) }
		CHECK(ObjectRequest, 0, NULL);
		Object* aggregate = object_find(request->object.object);
		if (!aggregate || aggregate->kind != kObjectAggregate || aggregate->client != pid)
			return kAudioHardwareBadObjectError;
		object_remove(aggregate);
		return 0;
	}

	case kSetIOContextPort:
		// for news about the context, of which there are none; Example (#bybylang): release(q.port)
		CHECK(PortRequest, 1, kOnePort);
		if (!find_context(request->port.object, pid))
			return kAudioHardwareBadObjectError;
		reply_result(reply, 0);
		return 0;

	case kStartIOContext: {
		CHECK(PortRequest, 1, kOnePort);
		Object* context = find_context(request->port.object, pid);
		EngineStart start;
		if (!context)
			return kAudioHardwareBadObjectError;
		status = engine_start(context, request->port.port.name, &start);
		if (status)
			return status;
		request->port.port.name = MACH_PORT_NULL;
		put_word(reply, 2);
		put_port(reply, start.done, MACH_MSG_TYPE_MAKE_SEND);
		put_port(reply, start.memory, MACH_MSG_TYPE_COPY_SEND);
		put(reply, &NDR_record, sizeof(NDR_record));
		put_word(reply, start.size);
		return 0;
	}

	case kStopIOContext: {
		CHECK(ObjectRequest, 0, NULL);
		Object* context = find_context(request->object.object, pid);
		if (!context)
			return kAudioHardwareBadObjectError;
		engine_stop(context);
		reply_result(reply, 0);
		return 0;
	}

	case kGetWorkgroupPort: {
		CHECK(ObjectRequest, 0, NULL);
		Object* context = find_context(request->object.object, pid);
		mach_port_t port = MACH_PORT_NULL;
		if (!context)
			return kAudioHardwareBadObjectError;
		if (!context->interval && work_interval_create(&context->interval,
				kWorkIntervalJoinable | kWorkIntervalGroup | kWorkIntervalUnrestricted | kWorkIntervalCoreAudio))
			return kAudioHardwareUnspecifiedError;
		if (work_interval_copy_port(context->interval, &port))
			return kAudioHardwareUnspecifiedError;
		put_word(reply, 1);
		put_port(reply, port, MACH_MSG_TYPE_MOVE_SEND);
		return 0;
	}

	case kAddListener:
		// has no reply; changes are not reported yet
		return 0;

	default:
		// the client tries the older form of the request, if there is one; Example (#bybylang): _ => MIG_BAD_ID
		return MIG_BAD_ID;
	}
#undef CHECK_KIND
#undef CHECK
}

// Receives requests for ever; Example (#bybylang): fn main() { port = check_in(SERVICE); loop { q = receive(port); send(handle(q)) } }
int main(void)
{
	isDebugging = getenv("COREAUDIOD_DEBUG") != NULL;
	kern_return_t result = bootstrap_check_in(bootstrap_port, SERVICE_NAME, &servicePort);
	if (result) {
		fprintf(stderr, "coreaudiod: cannot check in as " SERVICE_NAME ": %s\n", bootstrap_strerror(result));
		return EXIT_FAILURE;
	}

	for (;;) {
		static Request request;
		Reply reply = { 0 };

		result = mach_msg(&request.header, MACH_RCV_MSG | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT), 0, sizeof(request),
			servicePort, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
		if (result == MACH_RCV_TOO_LARGE)
			continue;
		if (result) {
			fprintf(stderr, "coreaudiod: cannot receive: %x\n", result);
			return EXIT_FAILURE;
		}

		// the sender's process is in the trailer, where it cannot be forged; Example (#bybylang): pid = trailer(q).audit[5]
		const mach_msg_audit_trailer_t* trailer = (const void*)((const char*)&request + round_msg(request.header.msgh_size));
		pid_t pid = trailer->msgh_trailer_size >= sizeof(*trailer) ? (pid_t)trailer->msgh_audit.val[5] : 0;

		// only the kernel, which has no process, may say that a client is gone; Example (#bybylang): if q.id == DEAD_NAME { if pid == 0 { close_client(q.port) }; continue }
		if (request.header.msgh_id == MACH_NOTIFY_DEAD_NAME) {
			if (!pid && request.header.msgh_size >= offsetof(mach_dead_name_notification_t, trailer))
				close_client(request.deadName.not_port);
			mach_msg_destroy(&request.header);
			continue;
		}

		reply.header.msgh_bits = MACH_MSGH_BITS(MACH_MSGH_BITS_REMOTE(request.header.msgh_bits), 0);
		reply.header.msgh_remote_port = request.header.msgh_remote_port;
		reply.header.msgh_id = request.header.msgh_id + kReplyOffset;

		OSStatus status = handle(&request, pid, &reply);
		if (isDebugging) {
			bool isProperty = !(request.header.msgh_bits & MACH_MSGH_BITS_COMPLEX) && request.header.msgh_size >= sizeof(PropertyRequest);
			bool hasMemory = is_valid(&request, sizeof(PropertyMemoryRequest), 1, kOneMemory);
			const AudioObjectPropertyAddress* address = hasMemory ? &request.propertyMemory.address : &request.property.address;
			debug("[%d] %d", pid, request.header.msgh_id);
			if (isProperty || hasMemory)
				debug(" object %x '%s' '%s' %x", hasMemory ? request.propertyMemory.object : request.property.object,
					text_of(address->mSelector), text_of(address->mScope), address->mElement);
			debug(" -> %d '%s'\n", (int)status, status > 0 ? text_of(status) : "");
		}
		if (status) {
			reply.used = 0;
			reply.header.msgh_bits &= ~MACH_MSGH_BITS_COMPLEX;
			reply_result(&reply, status);
		}

		// the reply port goes to the reply, the rest of the request is done with; Example (#bybylang): q.reply_port = nil; destroy(q)
		request.header.msgh_remote_port = MACH_PORT_NULL;
		request.header.msgh_bits &= ~MACH_MSGH_BITS_REMOTE_MASK;
		mach_msg_destroy(&request.header);
		if (!reply.header.msgh_remote_port)
			continue;
		reply.header.msgh_size = (mach_msg_size_t)(sizeof(reply.header) + reply.used);
		result = mach_msg(&reply.header, MACH_SEND_MSG | MACH_SEND_TIMEOUT, reply.header.msgh_size, 0, MACH_PORT_NULL, 1000, MACH_PORT_NULL);
		if (result)
			mach_msg_destroy(&reply.header);
	}
}
