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

#include "DAPrivate.h"
#include "DAProtocol.h"

#include <DiskArbitration/DiskArbitrationPrivate.h>

// The daemon sends the volume path as a path and UUIDs as strings (see DAProtocol.h).
static void restoreValueTypes(CFMutableDictionaryRef description)
{
	CFTypeRef path = CFDictionaryGetValue(description, kDADiskDescriptionVolumePathKey);
	if (path != NULL && CFGetTypeID(path) == CFStringGetTypeID())
	{
		CFURLRef url = CFURLCreateWithFileSystemPath(NULL, path, kCFURLPOSIXPathStyle, true);
		if (url != NULL)
		{
			CFDictionarySetValue(description, kDADiskDescriptionVolumePathKey, url);
			CFRelease(url);
		}
	}

	const CFStringRef uuidKeys[] = { kDADiskDescriptionVolumeUUIDKey, kDADiskDescriptionMediaUUIDKey };
	for (size_t i = 0; i < sizeof(uuidKeys) / sizeof(uuidKeys[0]); i++)
	{
		CFTypeRef string = CFDictionaryGetValue(description, uuidKeys[i]);
		if (string == NULL || CFGetTypeID(string) != CFStringGetTypeID())
			continue;
		CFUUIDRef uuid = CFUUIDCreateFromString(NULL, string);
		if (uuid != NULL)
		{
			CFDictionarySetValue(description, uuidKeys[i], uuid);
			CFRelease(uuid);
		}
	}
}

// The dictionary in a binary property list; NULL for anything else.
static CFMutableDictionaryRef dictionaryFromBytes(const void* bytes, size_t length)
{
	CFDataRef data = CFDataCreate(NULL, bytes, length);
	CFPropertyListRef list = CFPropertyListCreateWithData(NULL, data, kCFPropertyListMutableContainers, NULL, NULL);
	CFRelease(data);
	if (list != NULL && CFGetTypeID(list) != CFDictionaryGetTypeID())
	{
		CFRelease(list);
		list = NULL;
	}
	return (CFMutableDictionaryRef) list;
}

static CFMutableDictionaryRef descriptionFromBytes(const void* bytes, size_t length)
{
	CFMutableDictionaryRef description = dictionaryFromBytes(bytes, length);
	if (description != NULL)
		restoreValueTypes(description);
	return description;
}

#if defined(__ppc__)

#include <mach/mach.h>
#include <servers/bootstrap.h>
#include <stdlib.h>
#include <string.h>

// One request and its reply (DAProtocol.h). The caller releases the reply; NULL if the daemon cannot be reached.
static CFMutableDictionaryRef sendRequest(CFDictionaryRef request)
{
	mach_port_t service = MACH_PORT_NULL, reply = MACH_PORT_NULL;
	CFMutableDictionaryRef answer = NULL;
	CFDataRef data = CFPropertyListCreateData(NULL, request, kCFPropertyListBinaryFormat_v1_0, 0, NULL);
	DAMessage* message = calloc(1, sizeof(DAMessage) + sizeof(mach_msg_max_trailer_t));

	if (data != NULL && message != NULL && CFDataGetLength(data) <= DA_MESSAGE_LIMIT &&
		bootstrap_look_up(bootstrap_port, DA_MESSAGE_SERVICE_NAME, &service) == KERN_SUCCESS &&
		mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &reply) == KERN_SUCCESS)
	{
		uint32_t length = (uint32_t) CFDataGetLength(data);
		for (int i = 0; i < 4; i++)
			message->length[i] = (uint8_t) (length >> (24 - 8 * i));
		memcpy(message->bytes, CFDataGetBytePtr(data), length);
		message->header.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE);
		message->header.msgh_size = (mach_msg_size_t) ((sizeof(mach_msg_header_t) + 4 + length + 3) & ~3u);
		message->header.msgh_remote_port = service;
		message->header.msgh_local_port = reply;
		message->header.msgh_id = DA_MESSAGE_ID;

		// (the daemon answers an unmount after its approval round, which it ends itself after ten seconds)
		if (mach_msg(&message->header, MACH_SEND_MSG, message->header.msgh_size, 0, MACH_PORT_NULL,
				MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL) == MACH_MSG_SUCCESS &&
			mach_msg(&message->header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof(DAMessage) + sizeof(mach_msg_max_trailer_t),
				reply, 60000, MACH_PORT_NULL) == MACH_MSG_SUCCESS && message->header.msgh_id == DA_MESSAGE_ID)
		{
			length = 0;
			for (int i = 0; i < 4; i++)
				length = length << 8 | message->length[i];
			if (length <= DA_MESSAGE_LIMIT && sizeof(mach_msg_header_t) + 4 + length <= message->header.msgh_size)
				answer = dictionaryFromBytes(message->bytes, length);
		}
	}

	if (reply != MACH_PORT_NULL)
		mach_port_mod_refs(mach_task_self(), reply, MACH_PORT_RIGHT_RECEIVE, -1);
	if (service != MACH_PORT_NULL)
		mach_port_deallocate(mach_task_self(), service);
	free(message);
	if (data != NULL)
		CFRelease(data);
	return answer;
}

static CFMutableDictionaryRef newRequest(const char* op, const char* key, const char* value)
{
	CFMutableDictionaryRef request = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	const char* entries[][2] = { { DA_KEY_OP, op }, { key, value } };
	for (int i = 0; i < 2; i++)
	{
		CFStringRef k = CFStringCreateWithCString(NULL, entries[i][0], kCFStringEncodingUTF8);
		CFStringRef v = CFStringCreateWithCString(NULL, entries[i][1], kCFStringEncodingUTF8);
		if (k != NULL && v != NULL)
			CFDictionarySetValue(request, k, v);
		if (k != NULL)
			CFRelease(k);
		if (v != NULL)
			CFRelease(v);
	}
	return request;
}

CFDictionaryRef _DAClientCopyDescription(DASessionRef session, const char* name)
{
	(void) session;
	CFMutableDictionaryRef request = newRequest(DA_OP_DESCRIBE, DA_KEY_NAME, name);
	CFMutableDictionaryRef reply = sendRequest(request);
	CFRelease(request);
	if (reply == NULL)
		return NULL;

	CFDictionaryRef description = NULL;
	CFTypeRef data = CFDictionaryGetValue(reply, CFSTR(DA_KEY_DESCRIPTION));
	if (data != NULL && CFGetTypeID(data) == CFDataGetTypeID())
		description = descriptionFromBytes(CFDataGetBytePtr(data), CFDataGetLength(data));
	CFRelease(reply);
	return description;
}

bool _DAClientLookupPath(DASessionRef session, const char* path, char* name, size_t size)
{
	(void) session;
	CFMutableDictionaryRef request = newRequest(DA_OP_LOOKUP_PATH, DA_KEY_PATH, path);
	CFMutableDictionaryRef reply = sendRequest(request);
	CFRelease(request);
	if (reply == NULL)
		return false;

	CFTypeRef found = CFDictionaryGetValue(reply, CFSTR(DA_KEY_NAME));
	bool ok = found != NULL && CFGetTypeID(found) == CFStringGetTypeID() &&
		CFStringGetCString(found, name, size, kCFStringEncodingUTF8);
	CFRelease(reply);
	return ok;
}

DAReturn _DAClientPerform(const char* op, const char* name, uint64_t options, CFStringRef* string)
{
	CFMutableDictionaryRef request = newRequest(op, DA_KEY_NAME, name);
	long long value = (long long) options;
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberLongLongType, &value);
	CFDictionarySetValue(request, CFSTR(DA_KEY_OPTIONS), number);
	CFRelease(number);
	CFMutableDictionaryRef reply = sendRequest(request);
	CFRelease(request);

	*string = NULL;
	if (reply == NULL)
		return kDAReturnError;

	long long status = 0;
	CFTypeRef found = CFDictionaryGetValue(reply, CFSTR(DA_KEY_STATUS));
	if (found == NULL || CFGetTypeID(found) != CFNumberGetTypeID() || !CFNumberGetValue(found, kCFNumberLongLongType, &status))
		status = kDAReturnError;
	found = CFDictionaryGetValue(reply, CFSTR(DA_KEY_STRING));
	if (found != NULL && CFGetTypeID(found) == CFStringGetTypeID())
		*string = CFRetain(found);
	CFRelease(reply);
	return (DAReturn) status;
}

#else
#include <errno.h>
#include <string.h>

xpc_object_t _DAClientRequest(DASessionRef session, xpc_object_t message)
{
	if (session == NULL || session->connection == NULL)
		return NULL;

	xpc_object_t reply = xpc_connection_send_message_with_reply_sync(session->connection, message);
	if (reply != NULL && xpc_get_type(reply) != XPC_TYPE_DICTIONARY)
	{
		xpc_release(reply);
		return NULL;
	}
	return reply;
}

int _DADiskAttachImage(DASessionRef session, int fd, const char* kind, const char* scheme,
	const char* volumeName, uint64_t volumeSize, uint32_t blockSize, char* diskName, size_t diskNameSize)
{
	if (session == NULL || fd < 0 || kind == NULL || scheme == NULL || volumeName == NULL || diskName == NULL || diskNameSize < 32)
		return EINVAL;

	xpc_object_t request = xpc_dictionary_create(NULL, NULL, 0);
	if (request == NULL)
		return ENOMEM;
	xpc_dictionary_set_string(request, DA_KEY_OP, DA_OP_ATTACH_IMAGE);
	xpc_dictionary_set_fd(request, DA_KEY_IMAGE_FD, fd);
	xpc_dictionary_set_string(request, DA_KEY_IMAGE_KIND, kind);
	xpc_dictionary_set_string(request, DA_KEY_IMAGE_SCHEME, scheme);
	xpc_dictionary_set_string(request, DA_KEY_VOLUME_NAME, volumeName);
	xpc_dictionary_set_uint64(request, DA_KEY_VOLUME_SIZE, volumeSize);
	xpc_dictionary_set_uint64(request, DA_KEY_VOLUME_BLOCK, blockSize);
	xpc_object_t reply = _DAClientRequest(session, request);
	xpc_release(request);
	if (reply == NULL)
		return EIO;

	int error = (int) xpc_dictionary_get_int64(reply, DA_KEY_ERRNO);
	if (error == 0)
	{
		const char* name = xpc_dictionary_get_string(reply, DA_KEY_NAME);
		if (name == NULL)
			error = EIO;
		else if (strlcpy(diskName, name, diskNameSize) >= diskNameSize)
			error = ENAMETOOLONG;
	}
	xpc_release(reply);
	return error;
}

int _DADiskCopyImageDescriptor(DASessionRef session, const char* diskName)
{
	if (session == NULL || diskName == NULL)
	{
		errno = EINVAL;
		return -1;
	}

	xpc_object_t request = xpc_dictionary_create(NULL, NULL, 0);
	if (request == NULL)
	{
		errno = ENOMEM;
		return -1;
	}
	xpc_dictionary_set_string(request, DA_KEY_OP, DA_OP_IMAGE_DESCRIPTOR);
	xpc_dictionary_set_string(request, DA_KEY_NAME, diskName);
	xpc_object_t reply = _DAClientRequest(session, request);
	xpc_release(request);
	if (reply == NULL)
	{
		errno = EIO;
		return -1;
	}

	int error = (int) xpc_dictionary_get_int64(reply, DA_KEY_ERRNO);
	int fd = error == 0 ? xpc_dictionary_dup_fd(reply, DA_KEY_IMAGE_FD) : -1;
	xpc_release(reply);
	if (fd < 0)
		errno = error ? error : EIO;
	return fd;
}

CFStringRef _DADiskCopyImageSource(DASessionRef session, const char* diskName)
{
	if (session == NULL || diskName == NULL)
		return NULL;
	xpc_object_t request = xpc_dictionary_create(NULL, NULL, 0);
	if (request == NULL)
		return NULL;
	xpc_dictionary_set_string(request, DA_KEY_OP, DA_OP_IMAGE_SOURCE);
	xpc_dictionary_set_string(request, DA_KEY_NAME, diskName);
	xpc_object_t reply = _DAClientRequest(session, request);
	xpc_release(request);
	if (reply == NULL)
		return NULL;

	const char* path = xpc_dictionary_get_string(reply, DA_KEY_PATH);
	CFStringRef source = path != NULL ? CFStringCreateWithCString(NULL, path, kCFStringEncodingUTF8) : NULL;
	xpc_release(reply);
	return source;
}

CFArrayRef _DADiskCopyAttachedImages(DASessionRef session)
{
	if (session == NULL)
		return NULL;
	xpc_object_t request = xpc_dictionary_create(NULL, NULL, 0);
	if (request == NULL)
		return NULL;
	xpc_dictionary_set_string(request, DA_KEY_OP, DA_OP_IMAGE_LIST);
	xpc_object_t reply = _DAClientRequest(session, request);
	xpc_release(request);
	if (reply == NULL)
		return NULL;

	xpc_object_t images = xpc_dictionary_get_value(reply, DA_KEY_IMAGES);
	CFMutableArrayRef result = images && xpc_get_type(images) == XPC_TYPE_ARRAY
		? CFArrayCreateMutable(NULL, xpc_array_get_count(images), &kCFTypeArrayCallBacks) : NULL;
	if (result && !xpc_array_apply(images, ^bool(size_t index, xpc_object_t entry) {
		(void) index;
		const char* name = xpc_dictionary_get_string(entry, DA_KEY_NAME);
		const char* path = xpc_dictionary_get_string(entry, DA_KEY_PATH);
		if (!name || !path)
			return false;
		CFStringRef disk = CFStringCreateWithCString(NULL, name, kCFStringEncodingUTF8);
		CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*) path, strlen(path), false);
		const void* keys[] = { CFSTR("BSD Name"), CFSTR("Image URL") };
		const void* values[] = { disk, url };
		CFDictionaryRef image = disk && url ? CFDictionaryCreate(NULL, keys, values, 2,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks) : NULL;
		if (disk)
			CFRelease(disk);
		if (url)
			CFRelease(url);
		if (image == NULL)
			return false;
		CFArrayAppendValue(result, image);
		CFRelease(image);
		return true;
	})) {
		CFRelease(result);
		result = NULL;
	}
	xpc_release(reply);
	return result;
}

CFMutableArrayRef _DADiskCopyImageEntities(DASessionRef session, const char* diskName)
{
	if (session == NULL || diskName == NULL)
		return NULL;
	xpc_object_t request = xpc_dictionary_create(NULL, NULL, 0);
	if (request == NULL)
		return NULL;
	xpc_dictionary_set_string(request, DA_KEY_OP, DA_OP_IMAGE_ENTITIES);
	xpc_dictionary_set_string(request, DA_KEY_NAME, diskName);
	xpc_object_t reply = _DAClientRequest(session, request);
	xpc_release(request);
	if (reply == NULL)
		return NULL;

	xpc_object_t entities = xpc_dictionary_get_value(reply, DA_KEY_ENTITIES);
	CFMutableArrayRef result = NULL;
	if (entities && xpc_get_type(entities) == XPC_TYPE_ARRAY)
	{
		result = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
		if (result)
		{
			xpc_array_apply(entities, ^bool(size_t index, xpc_object_t item) {
				(void) index;
				const char* name = xpc_dictionary_get_string(item, DA_KEY_NAME);
				const char* content = xpc_dictionary_get_string(item, DA_KEY_CONTENT);
				if (!name || !content)
					return true;
				CFStringRef disk = CFStringCreateWithCString(NULL, name, kCFStringEncodingUTF8);
				CFStringRef type = CFStringCreateWithCString(NULL, content, kCFStringEncodingUTF8);
				if (disk && type)
				{
					CFMutableDictionaryRef entity = CFDictionaryCreateMutable(NULL, 0,
						&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
					if (entity)
					{
						CFDictionarySetValue(entity, CFSTR("BSD Name"), disk);
						CFDictionarySetValue(entity, CFSTR("Content"), type);
						CFArrayAppendValue(result, entity);
						CFRelease(entity);
					}
				}
				if (disk)
					CFRelease(disk);
				if (type)
					CFRelease(type);
				return true;
			});
		}
	}
	xpc_release(reply);
	return result;
}

CFMutableDictionaryRef _DAClientDescriptionFromMessage(xpc_object_t message)
{
	size_t length;
	const void* bytes = xpc_dictionary_get_data(message, DA_KEY_DESCRIPTION, &length);
	return bytes != NULL ? descriptionFromBytes(bytes, length) : NULL;
}

CFDictionaryRef _DAClientCopyDescription(DASessionRef session, const char* name)
{
	xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);
	xpc_dictionary_set_string(message, DA_KEY_OP, DA_OP_DESCRIBE);
	xpc_dictionary_set_string(message, DA_KEY_NAME, name);
	xpc_object_t reply = _DAClientRequest(session, message);
	xpc_release(message);
	if (reply == NULL)
		return NULL;

	CFDictionaryRef description = _DAClientDescriptionFromMessage(reply);
	xpc_release(reply);
	return description;
}

bool _DAClientLookupPath(DASessionRef session, const char* path, char* name, size_t size)
{
	xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);
	xpc_dictionary_set_string(message, DA_KEY_OP, DA_OP_LOOKUP_PATH);
	xpc_dictionary_set_string(message, DA_KEY_PATH, path);
	xpc_object_t reply = _DAClientRequest(session, message);
	xpc_release(message);
	if (reply == NULL)
		return false;

	const char* found = xpc_dictionary_get_string(reply, DA_KEY_NAME);
	bool ok = found != NULL && strlcpy(name, found, size) < size;
	xpc_release(reply);
	return ok;
}
#endif
