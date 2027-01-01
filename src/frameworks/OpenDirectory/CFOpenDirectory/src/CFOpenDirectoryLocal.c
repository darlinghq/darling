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

/*
 The local directory node.

 Sessions, nodes, records and queries are CF types, so they can be retained,
 released and wrapped by the OpenDirectory.framework classes. There is one
 node, "/Local/Default", which serves the user and group accounts that
 Libinfo knows about (getpwnam_r(), getgrnam_r() and their enumerators); its
 UUIDs come from the membership API. "/Search" is the search node and, with
 nothing else configured, finds exactly what the local node holds.

 Records are snapshots of the account entry taken when the record is
 copied. Password hashes are never stored in a record or returned as an
 attribute; ODRecordVerifyPassword() asks Libinfo again.
*/

#include "../include/generated-stubs.h"
#include <CFOpenDirectory/CFOpenDirectoryPriv.h>
#include <CFOpenDirectory/CFOpenDirectoryConstants.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreFoundation/CFRuntime.h>
#include <dispatch/dispatch.h>
#include "od_api_client.h"
#include "od_passwd_file.h"
#include <opendirectory/odutils.h>

#include <errno.h>
#include <grp.h>
#include <membership.h>
#include <pthread.h>
#include <pwd.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <uuid/uuid.h>

const CFStringRef kODErrorDomainFramework = CFSTR("com.apple.OpenDirectory");

#define LOCAL_NODE_NAME CFSTR("/Local/Default")
#define SEARCH_NODE_NAME CFSTR("/Search")

// Bit that turns a match type into its case-insensitive variant
// (kODMatchInsensitiveEqualTo is kODMatchEqualTo | 0x100).
#define MATCH_INSENSITIVE_BIT 0x0100

struct __ODSession
{
	CFRuntimeBase base;
};

struct __ODNode
{
	CFRuntimeBase base;
	CFStringRef name;
};

struct __ODRecord
{
	CFRuntimeBase base;
	CFStringRef recordType;
	CFStringRef recordName;
	// attribute name -> CFArray of CFString values
	CFDictionaryRef attributes;
	// attributes changed by ODRecordSetValue() and not yet written back
	CFMutableSetRef changed;
	// UniqueID of a user record, -1 for other records
	long long uid;
};

struct __ODQuery
{
	CFRuntimeBase base;
	ODNodeRef node;
	CFArrayRef recordTypes;
	CFStringRef attribute;
	ODMatchType matchType;
	CFArrayRef values;
	CFIndex maxResults;
	// Asynchronous delivery, see ODQuerySetDispatchQueue(); all guarded by queryLock
	ODQueryCallback callback;
	void* callbackInfo;
	dispatch_queue_t queue;
};

#pragma mark - CF classes

static void nodeFinalize(CFTypeRef cf)
{
	struct __ODNode* node = (struct __ODNode*) cf;
	if (node->name)
		CFRelease(node->name);
}

static void recordFinalize(CFTypeRef cf)
{
	struct __ODRecord* record = (struct __ODRecord*) cf;
	if (record->recordType)
		CFRelease(record->recordType);
	if (record->recordName)
		CFRelease(record->recordName);
	if (record->attributes)
		CFRelease(record->attributes);
	if (record->changed)
		CFRelease(record->changed);
}

static void queryFinalize(CFTypeRef cf)
{
	struct __ODQuery* query = (struct __ODQuery*) cf;
	if (query->node)
		CFRelease(query->node);
	if (query->recordTypes)
		CFRelease(query->recordTypes);
	if (query->attribute)
		CFRelease(query->attribute);
	if (query->values)
		CFRelease(query->values);
	if (query->queue)
		dispatch_release(query->queue);
}

static const CFRuntimeClass sessionClass = { 0, "ODSession", NULL, NULL, NULL, NULL, NULL, NULL, NULL };
static const CFRuntimeClass nodeClass = { 0, "ODNode", NULL, NULL, nodeFinalize, NULL, NULL, NULL, NULL };
static const CFRuntimeClass recordClass = { 0, "ODRecord", NULL, NULL, recordFinalize, NULL, NULL, NULL, NULL };
static const CFRuntimeClass queryClass = { 0, "ODQuery", NULL, NULL, queryFinalize, NULL, NULL, NULL, NULL };

static CFTypeID sessionTypeID, nodeTypeID, recordTypeID, queryTypeID;
// Guards the attributes of records, which ODRecordSetValue() can replace
static pthread_mutex_t recordLock = PTHREAD_MUTEX_INITIALIZER;

static pthread_once_t classesOnce = PTHREAD_ONCE_INIT;

static void registerClasses(void)
{
	sessionTypeID = _CFRuntimeRegisterClass(&sessionClass);
	nodeTypeID = _CFRuntimeRegisterClass(&nodeClass);
	recordTypeID = _CFRuntimeRegisterClass(&recordClass);
	queryTypeID = _CFRuntimeRegisterClass(&queryClass);
}

static void* createInstance(CFAllocatorRef allocator, const CFTypeID* typeID, size_t size)
{
	pthread_once(&classesOnce, registerClasses);
	return (void*) _CFRuntimeCreateInstance(allocator, *typeID, size - sizeof(CFRuntimeBase), NULL);
}

CFTypeID ODSessionGetTypeID(void)
{
	pthread_once(&classesOnce, registerClasses);
	return sessionTypeID;
}

CFTypeID ODNodeGetTypeID(void)
{
	pthread_once(&classesOnce, registerClasses);
	return nodeTypeID;
}

CFTypeID ODRecordGetTypeID(void)
{
	pthread_once(&classesOnce, registerClasses);
	return recordTypeID;
}

CFTypeID ODQueryGetTypeID(void)
{
	pthread_once(&classesOnce, registerClasses);
	return queryTypeID;
}

static bool isA(CFTypeRef object, CFTypeID typeID)
{
	return object != NULL && CFGetTypeID(object) == typeID;
}

#pragma mark - Helpers

static void setError(CFErrorRef* error, CFIndex code)
{
	if (error != NULL)
		*error = CFErrorCreate(kCFAllocatorDefault, kODErrorDomainFramework, code, NULL);
}

static void setErrorText(CFErrorRef* error, CFIndex code, CFStringRef text)
{
	if (error == NULL)
		return;
	CFDictionaryRef info = text != NULL
			? CFDictionaryCreate(kCFAllocatorDefault, (const void**) &kCFErrorLocalizedDescriptionKey, (const void**) &text, 1,
				&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks)
			: NULL;
	*error = CFErrorCreate(kCFAllocatorDefault, kODErrorDomainFramework, code, info);
	if (info != NULL)
		CFRelease(info);
}

static void clearError(CFErrorRef* error)
{
	if (error != NULL)
		*error = NULL;
}

static CFStringRef createString(const char* s)
{
	return CFStringCreateWithCString(kCFAllocatorDefault, s, kCFStringEncodingUTF8);
}

// Returns a malloc'ed UTF-8 copy of the string, rejecting conversion failures and embedded NULs.
static char* copyCString(CFStringRef s)
{
	if (!isA(s, CFStringGetTypeID()))
		return NULL;

	CFIndex slen = CFStringGetLength(s);
	CFIndex max = CFStringGetMaximumSizeForEncoding(slen, kCFStringEncodingUTF8) + 1;
	CFIndex used = 0;
	char* buffer = malloc((size_t) max);
	if (buffer == NULL)
		return NULL;
	if (CFStringGetBytes(s, CFRangeMake(0, slen), kCFStringEncodingUTF8, 0, false, (UInt8*) buffer, max - 1, &used) != slen)
	{
		free(buffer);
		return NULL;
	}
	buffer[used] = '\0';
	if (strlen(buffer) != (size_t) used)
	{
		free(buffer);
		return NULL;
	}
	return buffer;
}

// Stores a single value for the attribute; consumes the value
static void addValue(CFMutableDictionaryRef attributes, CFStringRef attribute, CFStringRef value)
{
	if (value == NULL)
		return;

	CFArrayRef array = CFArrayCreate(kCFAllocatorDefault, (const void**) &value, 1, &kCFTypeArrayCallBacks);
	CFDictionarySetValue(attributes, attribute, array);
	CFRelease(array);
	CFRelease(value);
}

static void addCString(CFMutableDictionaryRef attributes, CFStringRef attribute, const char* value)
{
	if (value != NULL && value[0] != '\0')
		addValue(attributes, attribute, createString(value));
}

static void addNumber(CFMutableDictionaryRef attributes, CFStringRef attribute, long long value)
{
	addValue(attributes, attribute, CFStringCreateWithFormat(kCFAllocatorDefault, NULL, CFSTR("%lld"), value));
}

static void addUUID(CFMutableDictionaryRef attributes, const uuid_t uuid)
{
	uuid_string_t text;
	uuid_unparse_upper(uuid, text);
	addCString(attributes, kODAttributeTypeGUID, text);
}

static bool isRecordType(CFTypeRef type, CFStringRef wanted)
{
	return isA(type, CFStringGetTypeID()) && CFEqual(type, wanted);
}

static bool isSupportedRecordType(CFTypeRef type)
{
	return isRecordType(type, kODRecordTypeUsers) || isRecordType(type, kODRecordTypeGroups);
}

static void addRecordMeta(CFMutableDictionaryRef attributes, CFStringRef recordType)
{
	addValue(attributes, kODAttributeTypeRecordType, CFStringCreateCopy(kCFAllocatorDefault, recordType));
	// Records found through the search node also live in the local node.
	addValue(attributes, kODAttributeTypeMetaNodeLocation, CFStringCreateCopy(kCFAllocatorDefault, LOCAL_NODE_NAME));
}

static ODRecordRef createRecord(CFStringRef recordType, CFMutableDictionaryRef attributes, const char* name)
{
	struct __ODRecord* record = createInstance(kCFAllocatorDefault, &recordTypeID, sizeof(struct __ODRecord));
	if (record == NULL)
		return NULL;

	addRecordMeta(attributes, recordType);

	record->uid = -1;
	record->recordType = CFStringCreateCopy(kCFAllocatorDefault, recordType);
	record->recordName = createString(name);
	record->attributes = CFDictionaryCreateCopy(kCFAllocatorDefault, attributes);
	return record;
}

// The gecos field of an account holds comma separated parts: the full name,
// the office (building), the office phone and the home phone.
static CFStringRef const* gecosAttributes(void)
{
	static CFStringRef attributes[4];
	attributes[0] = kODAttributeTypeFullName;
	attributes[1] = kODAttributeTypeBuilding;
	attributes[2] = kODAttributeTypePhoneNumber;
	attributes[3] = kODAttributeTypeHomePhoneNumber;
	return attributes;
}

static void addGecos(CFMutableDictionaryRef attributes, const char* gecos)
{
	CFStringRef const* names = gecosAttributes();

	if (gecos == NULL)
		return;
	for (int i = 0; i < 4; i++)
	{
		const char* end = i < 3 ? strchr(gecos, ',') : NULL;
		size_t length = end != NULL ? (size_t) (end - gecos) : strlen(gecos);

		if (length > 0)
			addValue(attributes, names[i], CFStringCreateWithBytes(kCFAllocatorDefault,
					(const UInt8*) gecos, length, kCFStringEncodingUTF8, false));
		if (end == NULL)
			break;
		gecos = end + 1;
	}
}

static ODRecordRef createUserRecord(const struct passwd* pw)
{
	CFMutableDictionaryRef attributes = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	uuid_t uuid;

	addCString(attributes, kODAttributeTypeRecordName, pw->pw_name);
	addNumber(attributes, kODAttributeTypeUniqueID, (long long) pw->pw_uid);
	addNumber(attributes, kODAttributeTypePrimaryGroupID, (long long) pw->pw_gid);
	addGecos(attributes, pw->pw_gecos);
	addCString(attributes, kODAttributeTypeNFSHomeDirectory, pw->pw_dir);
	addCString(attributes, kODAttributeTypeUserShell, pw->pw_shell);
	if (mbr_uid_to_uuid(pw->pw_uid, uuid) == 0)
		addUUID(attributes, uuid);

	ODRecordRef record = createRecord(kODRecordTypeUsers, attributes, pw->pw_name);
	if (record != NULL)
		record->uid = (long long) pw->pw_uid;
	CFRelease(attributes);
	return record;
}

static ODRecordRef createGroupRecord(const struct group* gr)
{
	CFMutableDictionaryRef attributes = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	uuid_t uuid;

	addCString(attributes, kODAttributeTypeRecordName, gr->gr_name);
	addNumber(attributes, kODAttributeTypePrimaryGroupID, (long long) gr->gr_gid);
	if (mbr_gid_to_uuid(gr->gr_gid, uuid) == 0)
		addUUID(attributes, uuid);

	if (gr->gr_mem != NULL && gr->gr_mem[0] != NULL)
	{
		CFMutableArrayRef members = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
		for (char** member = gr->gr_mem; *member != NULL; member++)
		{
			CFStringRef value = createString(*member);
			if (value != NULL)
			{
				CFArrayAppendValue(members, value);
				CFRelease(value);
			}
		}
		CFDictionarySetValue(attributes, kODAttributeTypeGroupMembership, members);
		CFRelease(members);
	}

	ODRecordRef record = createRecord(kODRecordTypeGroups, attributes, gr->gr_name);
	CFRelease(attributes);
	return record;
}

// getpwent()/getgrent() keep process-wide iteration state
static pthread_mutex_t enumerationLock = PTHREAD_MUTEX_INITIALIZER;

static void appendRecord(CFMutableArrayRef records, ODRecordRef record)
{
	if (record != NULL)
	{
		CFArrayAppendValue(records, record);
		CFRelease(record);
	}
}

// All records of the type, in the order Libinfo enumerates them
static CFArrayRef copyAllRecords(CFTypeRef recordType)
{
	CFMutableArrayRef records = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);

	pthread_mutex_lock(&enumerationLock);
	if (isRecordType(recordType, kODRecordTypeUsers))
	{
		struct passwd* pw;
		setpwent();
		while ((pw = getpwent()) != NULL)
			appendRecord(records, createUserRecord(pw));
		endpwent();
	}
	else if (isRecordType(recordType, kODRecordTypeGroups))
	{
		struct group* gr;
		setgrent();
		while ((gr = getgrent()) != NULL)
			appendRecord(records, createGroupRecord(gr));
		endgrent();
	}
	pthread_mutex_unlock(&enumerationLock);

	return records;
}

// Record names are matched without regard to case, as the directory schema
// defines for them; this finds "Admin" when the account is "admin".
static ODRecordRef copyRecordIgnoringCase(CFTypeRef recordType, CFStringRef name)
{
	CFArrayRef all = copyAllRecords(recordType);
	ODRecordRef found = NULL;

	for (CFIndex i = 0; i < CFArrayGetCount(all) && found == NULL; i++)
	{
		ODRecordRef record = (ODRecordRef) CFArrayGetValueAtIndex(all, i);
		if (record->recordName != NULL
			&& CFStringCompare(record->recordName, name, kCFCompareCaseInsensitive) == kCFCompareEqualTo)
			found = (ODRecordRef) CFRetain(record);
	}

	CFRelease(all);
	return found;
}

static ODRecordRef copyRecordNamed(CFTypeRef recordType, CFStringRef name)
{
	char* cname = copyCString(name);
	ODRecordRef record = NULL;
	size_t size = 4096;

	if (cname == NULL)
		return NULL;

	for (;;)
	{
		char* buffer = malloc(size);
		int err;

		if (buffer == NULL)
			break;

		if (isRecordType(recordType, kODRecordTypeUsers))
		{
			struct passwd pw, *result = NULL;
			err = getpwnam_r(cname, &pw, buffer, size, &result);
			if (err == 0 && result != NULL)
				record = createUserRecord(result);
		}
		else
		{
			struct group gr, *result = NULL;
			err = getgrnam_r(cname, &gr, buffer, size, &result);
			if (err == 0 && result != NULL)
				record = createGroupRecord(result);
		}

		free(buffer);
		if (err != ERANGE || size >= 1024 * 1024)
			break;
		size *= 2;
	}

	free(cname);

	if (record == NULL)
		record = copyRecordIgnoringCase(recordType, name);
	return record;
}

#pragma mark - Session

ODSessionRef ODSessionCreate(CFAllocatorRef allocator, CFDictionaryRef options, CFErrorRef* error)
{
	(void) options;

	ODSessionRef session = createInstance(allocator, &sessionTypeID, sizeof(struct __ODSession));
	if (session == NULL)
		setError(error, kODErrorRecordParameterError);
	else
		clearError(error);
	return session;
}

CFArrayRef ODSessionCopyNodeNames(CFAllocatorRef allocator, ODSessionRef session, CFErrorRef* error)
{
	(void) session;
	const void* names[] = { LOCAL_NODE_NAME, SEARCH_NODE_NAME };

	clearError(error);
	return CFArrayCreate(allocator, names, 2, &kCFTypeArrayCallBacks);
}

#pragma mark - Node

static ODNodeRef createNode(CFAllocatorRef allocator, CFStringRef name)
{
	struct __ODNode* node = createInstance(allocator, &nodeTypeID, sizeof(struct __ODNode));
	if (node != NULL)
		node->name = CFRetain(name);
	return node;
}

ODNodeRef ODNodeCreateWithName(CFAllocatorRef allocator, ODSessionRef session, CFStringRef nodeName, CFErrorRef* error)
{
	(void) session;

	if (isA(nodeName, CFStringGetTypeID()))
	{
		if (CFEqual(nodeName, LOCAL_NODE_NAME))
		{
			clearError(error);
			return createNode(allocator, LOCAL_NODE_NAME);
		}
		if (CFEqual(nodeName, SEARCH_NODE_NAME))
		{
			clearError(error);
			return createNode(allocator, SEARCH_NODE_NAME);
		}
	}

	setError(error, kODErrorNodeUnknownName);
	return NULL;
}

ODNodeRef ODNodeCreateWithNodeType(CFAllocatorRef allocator, ODSessionRef session, ODNodeType nodeType, CFErrorRef* error)
{
	(void) session;

	switch (nodeType)
	{
		case kODNodeTypeLocalNodes:
			clearError(error);
			return createNode(allocator, LOCAL_NODE_NAME);
		case kODNodeTypeAuthentication:
		case kODNodeTypeNetwork:
			clearError(error);
			return createNode(allocator, SEARCH_NODE_NAME);
		default:
			setError(error, kODErrorNodeUnknownType);
			return NULL;
	}
}

CFStringRef ODNodeGetName(ODNodeRef node)
{
	return isA(node, ODNodeGetTypeID()) ? node->name : NULL;
}

static bool isSearchNode(ODNodeRef node)
{
	return CFEqual(node->name, SEARCH_NODE_NAME);
}

// The record types a node holds are the only node attribute callers ask for; the other keys have no
// value here and are left out, as for any attribute a node lacks.
CFDictionaryRef ODNodeCopyDetails(ODNodeRef node, CFArrayRef keys, CFErrorRef* error)
{
	if (!isA(node, ODNodeGetTypeID()) || (keys != NULL && !isA(keys, CFArrayGetTypeID())))
	{
		setError(error, kODErrorRecordParameterError);
		return NULL;
	}

	CFMutableDictionaryRef details = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	// No keys, or kDSAttributesAll (dscl reads a whole node that way), asks for everything known.
	bool all = keys == NULL;
	bool types = false;
	for (CFIndex i = 0; keys != NULL && i < CFArrayGetCount(keys); i++)
	{
		CFTypeRef key = CFArrayGetValueAtIndex(keys, i);
		all = all || (isA(key, CFStringGetTypeID()) && CFEqual(key, kODAttributeTypeAllAttributes));
		types = types || (isA(key, CFStringGetTypeID()) && CFEqual(key, kODAttributeTypeRecordType));
	}
	if (all || types)
	{
		const void* names[] = { kODRecordTypeUsers, kODRecordTypeGroups };
		CFArrayRef list = CFArrayCreate(kCFAllocatorDefault, names, 2, &kCFTypeArrayCallBacks);
		CFDictionarySetValue(details, kODAttributeTypeRecordType, list);
		CFRelease(list);
	}
	clearError(error);
	return details;
}

CFArrayRef ODNodeCopySubnodeNames(ODNodeRef node, CFErrorRef* error)
{
	if (!isA(node, ODNodeGetTypeID()))
	{
		setError(error, kODErrorRecordParameterError);
		return NULL;
	}

	// The search node searches the local node; the local node has none.
	if (isSearchNode(node))
	{
		const void* names[] = { LOCAL_NODE_NAME };
		clearError(error);
		return CFArrayCreate(kCFAllocatorDefault, names, 1, &kCFTypeArrayCallBacks);
	}

	setError(error, kODErrorPluginOperationNotSupported);
	return NULL;
}

CFArrayRef ODNodeCopyUnreachableSubnodeNames(ODNodeRef node, CFErrorRef* error)
{
	if (!isA(node, ODNodeGetTypeID()))
	{
		setError(error, kODErrorRecordParameterError);
		return NULL;
	}

	// NULL without an error means that every subnode is reachable.
	if (isSearchNode(node))
	{
		clearError(error);
		return NULL;
	}

	setError(error, kODErrorPluginOperationNotSupported);
	return NULL;
}

CFArrayRef ODNodeCopySupportedRecordTypes(ODNodeRef node, CFErrorRef* error)
{
	const void* types[] = { kODRecordTypeUsers, kODRecordTypeGroups };

	if (!isA(node, ODNodeGetTypeID()))
	{
		setError(error, kODErrorRecordParameterError);
		return NULL;
	}

	clearError(error);
	return CFArrayCreate(kCFAllocatorDefault, types, 2, &kCFTypeArrayCallBacks);
}

ODRecordRef ODNodeCopyRecord(ODNodeRef node, ODRecordType recordType, CFStringRef recordName, CFTypeRef attributes, CFErrorRef* error)
{
	// Records always carry every attribute this node has, so the requested
	// set is only a hint.
	(void) attributes;

	if (!isA(node, ODNodeGetTypeID()) || !isA(recordName, CFStringGetTypeID()))
	{
		setError(error, kODErrorRecordParameterError);
		return NULL;
	}
	if (!isSupportedRecordType(recordType))
	{
		setError(error, kODErrorRecordAttributeUnknownType);
		return NULL;
	}

	// A record that does not exist is not an error.
	clearError(error);
	return copyRecordNamed(recordType, recordName);
}

#pragma mark - Record

CFStringRef ODRecordGetRecordType(ODRecordRef record)
{
	return isA(record, ODRecordGetTypeID()) ? record->recordType : NULL;
}

CFStringRef ODRecordGetRecordName(ODRecordRef record)
{
	return isA(record, ODRecordGetTypeID()) ? record->recordName : NULL;
}

CFArrayRef ODRecordCopyValues(ODRecordRef record, ODAttributeType attribute, CFErrorRef* error)
{
	if (!isA(record, ODRecordGetTypeID()) || !isA(attribute, CFStringGetTypeID()))
	{
		setError(error, kODErrorRecordParameterError);
		return NULL;
	}

	// An attribute the record does not have yields NULL without an error.
	clearError(error);
	pthread_mutex_lock(&recordLock);
	CFArrayRef values = CFDictionaryGetValue(record->attributes, attribute);
	if (values != NULL)
		CFRetain(values);
	pthread_mutex_unlock(&recordLock);
	return values;
}

struct copyDetailsContext
{
	CFMutableDictionaryRef details;
	bool standard;
	bool native;
};

static void copyMatchingAttribute(const void* key, const void* value, void* rawContext)
{
	struct copyDetailsContext* ctx = rawContext;
	if (!isA(key, CFStringGetTypeID()))
		return;
	if ((ctx->standard && CFStringHasPrefix(key, CFSTR("dsAttrTypeStandard:")))
		|| (ctx->native && CFStringHasPrefix(key, CFSTR("dsAttrTypeNative:"))))
	{
		CFDictionarySetValue(ctx->details, key, value);
	}
}

CFDictionaryRef ODRecordCopyDetails(ODRecordRef record, CFArrayRef attributes, CFErrorRef* error)
{
	if (!isA(record, ODRecordGetTypeID()) || (attributes != NULL && !isA(attributes, CFArrayGetTypeID())))
	{
		setError(error, kODErrorRecordParameterError);
		return NULL;
	}

	clearError(error);
	pthread_mutex_lock(&recordLock);
	bool all = (attributes == NULL);
	CFIndex count = all ? 0 : CFArrayGetCount(attributes);
	bool standard = false;
	bool native = false;
	for (CFIndex i = 0; !all && i < count; i++)
	{
		CFTypeRef attribute = CFArrayGetValueAtIndex(attributes, i);
		if (!isA(attribute, CFStringGetTypeID()))
			continue;
		if (CFEqual(attribute, kODAttributeTypeAllAttributes))
		{
			all = true;
			break;
		}
		if (CFEqual(attribute, kODAttributeTypeStandardOnly))
			standard = true;
		else if (CFEqual(attribute, kODAttributeTypeNativeOnly))
			native = true;
	}

	if (all)
	{
		CFDictionaryRef copy = CFDictionaryCreateCopy(kCFAllocatorDefault, record->attributes);
		pthread_mutex_unlock(&recordLock);
		return copy;
	}

	CFMutableDictionaryRef details = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	if (details == NULL)
	{
		pthread_mutex_unlock(&recordLock);
		return NULL;
	}

	for (CFIndex i = 0; i < count; i++)
	{
		CFTypeRef attribute = CFArrayGetValueAtIndex(attributes, i);
		if (!isA(attribute, CFStringGetTypeID())
			|| CFEqual(attribute, kODAttributeTypeStandardOnly)
			|| CFEqual(attribute, kODAttributeTypeNativeOnly))
			continue;
		CFTypeRef values = CFDictionaryGetValue(record->attributes, attribute);
		if (values != NULL)
			CFDictionarySetValue(details, attribute, values);
	}

	if (standard || native)
	{
		struct copyDetailsContext ctx = { details, standard, native };
		CFDictionaryApplyFunction(record->attributes, copyMatchingAttribute, &ctx);
	}

	pthread_mutex_unlock(&recordLock);
	return details;
}

bool ODRecordAuthenticationAllowed(ODRecordRef record, CFErrorRef* error)
{
	if (!isA(record, ODRecordGetTypeID()) || !isRecordType(record->recordType, kODRecordTypeUsers))
	{
		setError(error, kODErrorRecordParameterError);
		return false;
	}

	// No account policies are kept, so any user may try to authenticate.
	clearError(error);
	return true;
}

// crypt() returns a static buffer
static pthread_mutex_t cryptLock = PTHREAD_MUTEX_INITIALIZER;

static bool constantTimeEquals(const char* a, const char* b)
{
	size_t la = strlen(a), lb = strlen(b);
	unsigned char diff = (la != lb);

	for (size_t i = 0; i < la && i < lb; i++)
		diff |= (unsigned char) (a[i] ^ b[i]);
	return diff == 0;
}

// Checks the password against the hash Libinfo returns for the account. An
// account without a usable hash (empty, "*" or disabled with "!") never
// verifies, and Libinfo hands out hashes only to callers allowed to see them.
static bool verifyAgainstAccountEx(const char* name, const char* password, bool* hasHash)
{
	size_t size = 4096;
	bool matches = false;

	if (hasHash != NULL)
		*hasHash = false;

	for (;;)
	{
		char* buffer = malloc(size);
		struct passwd pw, *result = NULL;
		int err;

		if (buffer == NULL)
			return false;

		err = getpwnam_r(name, &pw, buffer, size, &result);
		if (err == 0 && result != NULL)
		{
			const char* hash = result->pw_passwd;
			if (hash != NULL && strlen(hash) > 2 && hash[0] != '*' && hash[0] != '!')
			{
				if (hasHash != NULL)
					*hasHash = true;
				pthread_mutex_lock(&cryptLock);
				const char* computed = crypt(password, hash);
				matches = computed != NULL && constantTimeEquals(computed, hash);
				pthread_mutex_unlock(&cryptLock);
			}
		}

		memset(buffer, 0, size);
		free(buffer);
		if (err != ERANGE || size >= 1024 * 1024)
			break;
		size *= 2;
	}

	return matches;
}

static bool verifyAgainstAccount(const char* name, const char* password)
{
	return verifyAgainstAccountEx(name, password, NULL);
}

bool ODRecordVerifyPassword(ODRecordRef record, CFStringRef password, CFErrorRef* error)
{
	if (!isA(record, ODRecordGetTypeID()) || !isRecordType(record->recordType, kODRecordTypeUsers)
		|| !isA(password, CFStringGetTypeID()))
	{
		setError(error, kODErrorRecordParameterError);
		return false;
	}

	char* name = copyCString(record->recordName);
	char* given = copyCString(password);
	bool matches = name != NULL && given != NULL && verifyAgainstAccount(name, given);

	if (given != NULL)
	{
		memset(given, 0, strlen(given));
		free(given);
	}
	free(name);

	if (matches)
		clearError(error);
	else
		setError(error, kODErrorCredentialsInvalid);
	return matches;
}

#pragma mark - Changing records

// What the local node stores for a user: the shell and the parts of the
// gecos field. Everything else of an account (ids, home directory, password,
// groups) is not changed through the directory API here.
static bool isGecosAttribute(CFStringRef attribute)
{
	CFStringRef const* gecos = gecosAttributes();

	for (int i = 0; i < 4; i++)
	{
		if (CFEqual(attribute, gecos[i]))
			return true;
	}
	return false;
}

static bool isStoredUserAttribute(CFStringRef attribute)
{
	return isGecosAttribute(attribute) || CFEqual(attribute, kODAttributeTypeUserShell);
}

// Account changes are made by the account's owner or by root; the files they
// end up in are the ones the user database reads.
static bool callerMayChange(ODRecordRef record)
{
	if (geteuid() == 0)
		return true;
	pthread_mutex_lock(&recordLock);
	long long uid = record->uid;
	pthread_mutex_unlock(&recordLock);
	return uid == (long long) geteuid();
}

static bool valueIsStorable(CFStringRef value, bool forGecos)
{
	char* text = copyCString(value);
	bool ok = text != NULL && strpbrk(text, ":\n\r") == NULL && !(forGecos && strchr(text, ',') != NULL);
	free(text);
	return ok;
}

// Replaces the values of an attribute in the record's own copy and remembers
// that it has to be written back. values may be empty, which removes the
// attribute.
static bool changeValues(ODRecordRef record, CFStringRef attribute, CFArrayRef values, CFErrorRef* error)
{
	if (!isRecordType(record->recordType, kODRecordTypeUsers))
	{
		setError(error, kODErrorRecordReadOnlyNode);
		return false;
	}
	if (!isStoredUserAttribute(attribute) || !callerMayChange(record))
	{
		setError(error, kODErrorRecordPermissionError);
		return false;
	}
	if (CFArrayGetCount(values) > 1)
	{
		setError(error, kODErrorRecordAttributeValueSchemaError);
		return false;
	}
	for (CFIndex i = 0; i < CFArrayGetCount(values); i++)
	{
		CFTypeRef value = CFArrayGetValueAtIndex(values, i);
		if (!isA(value, CFStringGetTypeID()))
		{
			setError(error, kODErrorRecordParameterError);
			return false;
		}
		if (!valueIsStorable(value, isGecosAttribute(attribute)))
		{
			setError(error, kODErrorRecordAttributeValueSchemaError);
			return false;
		}
	}

	pthread_mutex_lock(&recordLock);
	CFMutableDictionaryRef attributes = CFDictionaryCreateMutableCopy(kCFAllocatorDefault, 0, record->attributes);
	if (CFArrayGetCount(values) == 0)
		CFDictionaryRemoveValue(attributes, attribute);
	else
		CFDictionarySetValue(attributes, attribute, values);
	CFRelease(record->attributes);
	record->attributes = attributes;
	if (record->changed == NULL)
		record->changed = CFSetCreateMutable(kCFAllocatorDefault, 0, &kCFTypeSetCallBacks);
	CFSetAddValue(record->changed, attribute);
	pthread_mutex_unlock(&recordLock);

	clearError(error);
	return true;
}

// Flat-file accounts are stored by this process, other users and groups by opendirectoryd (below).
typedef enum { ROUTE_FLAT, ROUTE_DAEMON, ROUTE_ERROR } route_t;
static route_t routeOf(ODRecordRef record, CFErrorRef* error);
static bool changeThroughDaemon(ODRecordRef record, odapi_op_t op, CFStringRef attribute, CFTypeRef valueOrValues, CFErrorRef* error);
static bool changeFlat(ODRecordRef record, odapi_op_t op, CFStringRef attribute, CFTypeRef valueOrValues, CFErrorRef* error);

bool ODRecordSetValue(ODRecordRef record, ODAttributeType attribute, CFTypeRef valueOrValues, CFErrorRef* error)
{
	if (!isA(record, ODRecordGetTypeID()) || !isA(attribute, CFStringGetTypeID()) || valueOrValues == NULL)
	{
		setError(error, kODErrorRecordParameterError);
		return false;
	}

	CFArrayRef values;
	if (isA(valueOrValues, CFArrayGetTypeID()))
		values = CFRetain(valueOrValues);
	else
		values = CFArrayCreate(kCFAllocatorDefault, &valueOrValues, 1, &kCFTypeArrayCallBacks);

	route_t route = routeOf(record, error);
	bool ok = route == ROUTE_DAEMON ? changeThroughDaemon(record, ODAPI_SET, attribute, values, error)
			: route == ROUTE_FLAT && changeFlat(record, ODAPI_SET, attribute, values, error);
	CFRelease(values);
	return ok;
}

bool ODRecordAddValue(ODRecordRef record, ODAttributeType attribute, CFTypeRef value, CFErrorRef* error)
{
	if (!isA(record, ODRecordGetTypeID()) || !isA(attribute, CFStringGetTypeID()) || !isA(value, CFStringGetTypeID()))
	{
		setError(error, kODErrorRecordParameterError);
		return false;
	}

	route_t route = routeOf(record, error);
	if (route == ROUTE_ERROR)
		return false;
	if (route == ROUTE_DAEMON)
		return changeThroughDaemon(record, ODAPI_ADD, attribute, value, error);

	return changeFlat(record, ODAPI_ADD, attribute, value, error);
}

bool ODRecordRemoveValue(ODRecordRef record, ODAttributeType attribute, CFTypeRef value, CFErrorRef* error)
{
	if (!isA(record, ODRecordGetTypeID()) || !isA(attribute, CFStringGetTypeID()) || !isA(value, CFStringGetTypeID()))
	{
		setError(error, kODErrorRecordParameterError);
		return false;
	}

	route_t route = routeOf(record, error);
	if (route == ROUTE_ERROR)
		return false;
	if (route == ROUTE_DAEMON)
		return changeThroughDaemon(record, ODAPI_REMOVE, attribute, value, error);

	return changeFlat(record, ODAPI_REMOVE, attribute, value, error);
}

// First value of the attribute as a C string ("" when it has none)
static char* copyFirstValue(CFDictionaryRef attributes, CFStringRef attribute)
{
	CFArrayRef values = CFDictionaryGetValue(attributes, attribute);
	char* text = values != NULL && CFArrayGetCount(values) > 0 ? copyCString(CFArrayGetValueAtIndex(values, 0)) : NULL;
	return text != NULL ? text : strdup("");
}

// The gecos field made of the record's parts; trailing empty parts are left
// out as finger(1) writes them.
static char* copyGecos(CFDictionaryRef attributes)
{
	CFStringRef const* names = gecosAttributes();
	char* parts[4];
	size_t total = 4;
	int last = -1;

	for (int i = 0; i < 4; i++)
	{
		parts[i] = copyFirstValue(attributes, names[i]);
		total += strlen(parts[i]);
		if (parts[i][0] != '\0')
			last = i;
	}

	char* gecos = calloc(1, total);
	for (int i = 0; gecos != NULL && i <= last; i++)
	{
		if (i > 0)
			strcat(gecos, ",");
		strcat(gecos, parts[i]);
	}
	for (int i = 0; i < 4; i++)
		free(parts[i]);
	return gecos;
}

static CFIndex errorForErrno(int err)
{
	switch (err)
	{
		case EACCES:
		case EPERM:
			return kODErrorRecordPermissionError;
		case EROFS:
			return kODErrorRecordReadOnlyNode;
		case EINVAL:
			return kODErrorRecordAttributeValueSchemaError;
		default:
			return kODErrorPluginError;
	}
}

#pragma mark - Create and delete through opendirectoryd

// Whether a flat-file account (the files Libinfo reads first, and the only ones this node writes itself) has
// the name. Any error but a missing file is returned as a kODError: "I could not look" is never "no such name".
static CFIndex flatNameExists(bool user, CFStringRef name, bool* exists)
{
	static const struct { const char* path; enum odpw_format format; } userFiles[] = {
		{ "/etc/passwd", ODPW_PASSWD }, { "/etc/master.passwd", ODPW_MASTER },
	};
	static const struct { const char* path; enum odpw_format format; } groupFiles[] = {
		{ "/etc/group", ODPW_GROUP },
	};
	char* utf8 = copyCString(name);
	CFIndex result = 0;

	*exists = false;
	if (utf8 == NULL)
		return kODErrorRecordParameterError;
	for (size_t i = 0; i < (user ? 2 : 1) && !*exists && result == 0; i++)
	{
		int err = odpw_name_exists(user ? userFiles[i].path : groupFiles[i].path, user ? userFiles[i].format : groupFiles[i].format, utf8, exists);
		if (err != 0 && err != ENOENT)
			result = errorForErrno(err);
	}
	free(utf8);
	return result;
}

static bool callDaemon(CFStringRef function, CFIndex errorIndex, CFErrorRef* error, CFArrayRef* result, CFIndex nparams, CFStringRef type,
		CFStringRef name)
{
	CFDictionaryRef request = schema_construct_request(function, nparams, type, name);
	odapi_outcome_t outcome;

	if (request == NULL)
	{
		// The codec refuses what the daemon would: a value over its limits.
		setError(error, kODErrorRecordParameterError);
		return false;
	}
	odapi_call(odapi_xpc_send, ODAPI_TIMEOUT_NS, request, errorIndex, &outcome);
	CFRelease(request);

	if (outcome.code != 0)
	{
		setErrorText(error, (CFIndex) outcome.code, outcome.text);
		if (outcome.result != NULL)
			CFRelease(outcome.result);
	}
	else
	{
		*result = outcome.result;
	}
	if (outcome.text != NULL)
		CFRelease(outcome.text);
	return outcome.code == 0;
}

static bool parseUniqueID(CFArrayRef ids, long long* uid);

ODRecordRef ODNodeCreateRecord(ODNodeRef node, ODRecordType recordType, CFStringRef recordName, CFDictionaryRef attributeDict, CFErrorRef* error)
{
	if (!isA(node, ODNodeGetTypeID()) || !isA(recordName, CFStringGetTypeID()) || !isA(recordType, CFStringGetTypeID()))
	{
		setError(error, kODErrorRecordParameterError);
		return NULL;
	}
	if (!CFEqual(node->name, LOCAL_NODE_NAME) || !isSupportedRecordType(recordType))
	{
		setError(error, kODErrorRecordInvalidType);
		return NULL;
	}
	if (attributeDict != NULL && (!isA(attributeDict, CFDictionaryGetTypeID()) || CFDictionaryGetCount(attributeDict) != 0))
	{
		// The daemon creates a record with defaults; the attributes are set one by one afterwards.
		setError(error, kODErrorRecordParameterError);
		return NULL;
	}

	bool user = isRecordType(recordType, kODRecordTypeUsers);
	bool flat;
	CFIndex code = flatNameExists(user, recordName, &flat);
	if (code != 0 || flat)
	{
		setError(error, code != 0 ? code : kODErrorRecordAlreadyExists);
		return NULL;
	}

	CFArrayRef result = NULL;
	if (!callDaemon(CFSTR("ODNodeCreateRecord"), 0, error, &result, 2, recordType, recordName))
		return NULL;

	// A reply this client cannot read is a daemon error, though the record may exist now.
	CFTypeRef name = result != NULL ? schema_get_value_at_index(result, 0) : NULL;
	CFMutableDictionaryRef attributes = result != NULL ? odapi_copy_attributes(schema_get_value_at_index(result, 1)) : NULL;
	ODRecordRef record = NULL;
	if (isA(name, CFStringGetTypeID()) && attributes != NULL)
	{
		char* utf8 = copyCString(name);
		record = utf8 != NULL ? createRecord(recordType, attributes, utf8) : NULL;
		free(utf8);
		if (record != NULL && user)
		{
			CFArrayRef ids = CFDictionaryGetValue(attributes, kODAttributeTypeUniqueID);
			long long uid = 0;
			if (ids != NULL && CFArrayGetCount(ids) > 0)
			{
				if (!parseUniqueID(ids, &uid))
				{
					CFRelease(record);
					record = NULL;
				}
				else
				{
					record->uid = uid;
				}
			}
		}
	}
	if (attributes != NULL)
		CFRelease(attributes);
	if (result != NULL)
		CFRelease(result);
	if (record == NULL)
		setErrorText(error, kODErrorDaemonError, CFSTR("opendirectoryd sent a reply this client cannot read; the record may have been created"));
	else
		clearError(error);
	return record;
}

bool ODRecordDelete(ODRecordRef record, CFErrorRef* error)
{
	if (!isA(record, ODRecordGetTypeID()) || !isA(record->recordName, CFStringGetTypeID()))
	{
		setError(error, kODErrorRecordParameterError);
		return false;
	}
	if (!isSupportedRecordType(record->recordType))
	{
		setError(error, kODErrorRecordInvalidType);
		return false;
	}

	bool flat;
	CFIndex code = flatNameExists(isRecordType(record->recordType, kODRecordTypeUsers), record->recordName, &flat);
	if (code != 0 || flat)
	{
		// A flat-file account is read only here; chsh and chfn change its fields through ODRecordSynchronize().
		setError(error, code != 0 ? code : kODErrorRecordReadOnlyNode);
		return false;
	}

	CFArrayRef result = NULL;
	if (!callDaemon(CFSTR("ODRecordDelete"), 1, error, &result, 2, record->recordType, record->recordName))
		return false;
	if (result != NULL)
		CFRelease(result);
	clearError(error);
	return true;
}

// Where a change to this record goes: a flat-file account is stored by this process (changeValues and
// ODRecordSynchronize), any other user or group by opendirectoryd, at once. Sets *error when it cannot tell.
static route_t routeOf(ODRecordRef record, CFErrorRef* error)
{
	bool flat;
	CFIndex code;

	if (!isSupportedRecordType(record->recordType))
		return ROUTE_FLAT;   // the existing paths refuse these themselves
	code = flatNameExists(isRecordType(record->recordType, kODRecordTypeUsers), record->recordName, &flat);
	if (code != 0)
	{
		setError(error, code);
		return ROUTE_ERROR;
	}
	return flat ? ROUTE_FLAT : ROUTE_DAEMON;
}

// The flat-file path of the three changes: the record's own copy is changed and written by ODRecordSynchronize().
// A set takes an array of values, an add or remove one string.
static bool changeFlat(ODRecordRef record, odapi_op_t op, CFStringRef attribute, CFTypeRef valueOrValues, CFErrorRef* error)
{
	if (op == ODAPI_SET)
		return changeValues(record, attribute, valueOrValues, error);

	CFArrayRef current = ODRecordCopyValues(record, attribute, NULL);
	bool has = current != NULL && CFArrayGetCount(current) > 0;
	bool present = current != NULL && CFArrayContainsValue(current, CFRangeMake(0, CFArrayGetCount(current)), valueOrValues);
	if (current != NULL)
		CFRelease(current);

	CFArrayRef values;
	if (op == ODAPI_ADD)
	{
		// The attributes that can be stored hold one value each.
		if (has)
		{
			setError(error, kODErrorRecordAttributeValueSchemaError);
			return false;
		}
		values = CFArrayCreate(kCFAllocatorDefault, &valueOrValues, 1, &kCFTypeArrayCallBacks);
	}
	else
	{
		if (!present)
		{
			setError(error, kODErrorRecordAttributeValueNotFound);
			return false;
		}
		values = CFArrayCreate(kCFAllocatorDefault, NULL, 0, &kCFTypeArrayCallBacks);
	}
	bool ok = changeValues(record, attribute, values, error);
	CFRelease(values);
	return ok;
}

// A UniqueID of a reply: all decimal digits and a valid id, else it is not a record this client can use.
static bool parseUniqueID(CFArrayRef ids, long long* uid)
{
	char* text = copyCString(CFArrayGetValueAtIndex(ids, 0));
	bool ok = text != NULL && text[0] != '\0' && strspn(text, "0123456789") == strlen(text) && strlen(text) <= 10;

	if (ok)
	{
		*uid = strtoll(text, NULL, 10);
		ok = *uid < 4294967295LL;
	}
	free(text);
	return ok;
}

// Replaces the record's attributes with the stored record opendirectoryd returned; nothing is left to synchronize.
static bool applyReply(ODRecordRef record, CFArrayRef result)
{
	CFMutableDictionaryRef attributes = result != NULL ? odapi_copy_attributes(schema_get_value_at_index(result, 0)) : NULL;

	if (attributes == NULL)
		return false;
	addRecordMeta(attributes, record->recordType);
	CFArrayRef ids = CFDictionaryGetValue(attributes, kODAttributeTypeUniqueID);
	bool hasUid = ids != NULL && CFArrayGetCount(ids) > 0;
	long long uid = 0;

	if (hasUid && !parseUniqueID(ids, &uid))
	{
		CFRelease(attributes);
		return false;
	}
	CFDictionaryRef snapshot = CFDictionaryCreateCopy(kCFAllocatorDefault, attributes);

	pthread_mutex_lock(&recordLock);
	CFRelease(record->attributes);
	record->attributes = snapshot;
	if (record->changed != NULL)
		CFSetRemoveAllValues(record->changed);
	if (hasUid)
		record->uid = uid;
	pthread_mutex_unlock(&recordLock);
	CFRelease(attributes);
	return true;
}

static bool changeThroughDaemon(ODRecordRef record, odapi_op_t op, CFStringRef attribute, CFTypeRef valueOrValues, CFErrorRef* error)
{
	odapi_outcome_t outcome;
	bool ok = false;

	odapi_change(odapi_xpc_send, ODAPI_TIMEOUT_NS, op, record->recordType, record->recordName, attribute, valueOrValues, &outcome);
	if (outcome.code == kODErrorRecordNoLongerExists)
	{
		// Re-check flat files: recover if the account moved there, otherwise preserve 4104.
		route_t retryRoute = routeOf(record, error);
		if (retryRoute == ROUTE_FLAT)
			ok = changeFlat(record, op, attribute, valueOrValues, error);
		else if (retryRoute == ROUTE_DAEMON)
			setErrorText(error, (CFIndex) outcome.code, outcome.text);
	}
	else if (outcome.code != 0)
		setErrorText(error, (CFIndex) outcome.code, outcome.text);
	else if (!applyReply(record, outcome.result))
		setErrorText(error, kODErrorDaemonError, CFSTR("opendirectoryd sent a reply this client cannot read; the change may have been applied"));
	else
	{
		clearError(error);
		ok = true;
	}
	if (outcome.result != NULL)
		CFRelease(outcome.result);
	if (outcome.text != NULL)
		CFRelease(outcome.text);
	return ok;
}

bool ODRecordSynchronize(ODRecordRef record, CFErrorRef* error)
{
	if (!isA(record, ODRecordGetTypeID()))
	{
		setError(error, kODErrorRecordParameterError);
		return false;
	}
	pthread_mutex_lock(&recordLock);
	bool pending = record->changed != NULL && CFSetGetCount(record->changed) > 0;
	pthread_mutex_unlock(&recordLock);
	if (!pending && isRecordType(record->recordType, kODRecordTypeUsers))
	{
		clearError(error);
		return true;
	}
	route_t route = routeOf(record, error);
	if (route == ROUTE_ERROR)
		return false;
	if (route == ROUTE_DAEMON)
	{
		// Changes of a directory record were stored by opendirectoryd when they were made; pending flat changes
		// of a name that has left the flat files cannot be written.
		if (pending)
			setErrorText(error, kODErrorRecordParameterError, CFSTR("the pending changes were not written because the record moved out of the flat files"));
		else
			clearError(error);
		return !pending;
	}
	if (!isRecordType(record->recordType, kODRecordTypeUsers))
	{
		setError(error, kODErrorRecordReadOnlyNode);
		return false;
	}

	pthread_mutex_lock(&recordLock);
	CFDictionaryRef attributes = CFDictionaryCreateCopy(kCFAllocatorDefault, record->attributes);
	CFSetRef changed = record->changed != NULL ? CFSetCreateCopy(kCFAllocatorDefault, record->changed) : NULL;
	pthread_mutex_unlock(&recordLock);

	bool ok = false;
	if (changed == NULL || CFSetGetCount(changed) == 0)
	{
		// Nothing to write
		clearError(error);
		ok = true;
	}
	else if (!callerMayChange(record))
	{
		setError(error, kODErrorRecordPermissionError);
	}
	else
	{
		struct odpw_changes changes = { NULL, NULL };
		char* shell = NULL;
		char* gecos = NULL;
		char* name = copyCString(record->recordName);

		bool gecosChanged = false;

		if (CFSetContainsValue(changed, kODAttributeTypeUserShell))
			changes.shell = shell = copyFirstValue(attributes, kODAttributeTypeUserShell);
		for (int i = 0; i < 4; i++)
			gecosChanged = gecosChanged || CFSetContainsValue(changed, gecosAttributes()[i]);
		if (gecosChanged)
			changes.gecos = gecos = copyGecos(attributes);

		if (name == NULL || (gecosChanged && gecos == NULL))
		{
			setError(error, kODErrorPluginError);
		}
		else
		{
			// master.passwd first: it is what getpwnam() returns to root and
			// what passwd is derived from. A prefix may lack either file.
			static const struct { const char* path; enum odpw_format format; } files[] = {
				{ "/etc/master.passwd", ODPW_MASTER },
				{ "/etc/passwd", ODPW_PASSWD },
			};
			bool any = false;
			int err = 0;

			for (int i = 0; i < 2 && err == 0; i++)
			{
				bool found = false;
				err = odpw_update_user(files[i].path, files[i].format, name, &changes, &found);
				if (err == ENOENT)
					err = 0;
				any = any || found;
			}

			if (err != 0)
				setError(error, errorForErrno(err));
			else if (!any)
				setError(error, kODErrorRecordParameterError);
			else
			{
				pthread_mutex_lock(&recordLock);
				CFSetRemoveAllValues(record->changed);
				pthread_mutex_unlock(&recordLock);
				clearError(error);
				ok = true;
			}
		}

		free(shell);
		free(gecos);
		free(name);
	}

	CFRelease(attributes);
	if (changed != NULL)
		CFRelease(changed);
	return ok;
}

// The local node takes the account's own credentials. An account without a
// usable password (as the accounts of a Darling prefix are) is accepted for the
// user it belongs to and for root, since a process that runs as that user can
// already change the account's files.
bool ODRecordSetNodeCredentials(ODRecordRef record, CFStringRef username, CFStringRef password, CFErrorRef* error)
{
	if (!isA(record, ODRecordGetTypeID()) || !isA(username, CFStringGetTypeID()) || !isA(password, CFStringGetTypeID()))
	{
		setError(error, kODErrorCredentialsParameterError);
		return false;
	}

	char* name = copyCString(username);
	char* given = copyCString(password);
	bool hasHash = false;
	bool ok = false;

	if (name != NULL && given != NULL)
	{
		struct passwd pw, *result = NULL;
		char buffer[4096];

		ok = verifyAgainstAccountEx(name, given, &hasHash);
		if (!ok && !hasHash && getpwnam_r(name, &pw, buffer, sizeof(buffer), &result) == 0 && result != NULL)
			ok = geteuid() == 0 || result->pw_uid == geteuid();
	}

	if (given != NULL)
	{
		memset(given, 0, strlen(given));
		free(given);
	}
	free(name);

	if (ok)
		clearError(error);
	else
		setError(error, kODErrorCredentialsInvalid);
	return ok;
}

#pragma mark - Query

// Wraps a single value in an array; arrays are copied
static CFArrayRef copyAsArray(CFTypeRef valueOrList)
{
	if (valueOrList == NULL)
		return CFArrayCreate(kCFAllocatorDefault, NULL, 0, &kCFTypeArrayCallBacks);
	if (CFGetTypeID(valueOrList) == CFArrayGetTypeID())
		return CFArrayCreateCopy(kCFAllocatorDefault, valueOrList);
	return CFArrayCreate(kCFAllocatorDefault, &valueOrList, 1, &kCFTypeArrayCallBacks);
}

// Query values may be strings or UTF-8 data
static CFStringRef copyQueryValue(CFTypeRef value)
{
	if (isA(value, CFStringGetTypeID()))
		return CFRetain(value);
	if (isA(value, CFDataGetTypeID()))
		return CFStringCreateFromExternalRepresentation(kCFAllocatorDefault, value, kCFStringEncodingUTF8);
	return NULL;
}

ODQueryRef ODQueryCreateWithNode(CFAllocatorRef allocator, ODNodeRef node, CFTypeRef recordTypeOrList, ODAttributeType attribute,
	ODMatchType matchType, CFTypeRef queryValueOrList, CFTypeRef returnAttributeOrList, CFIndex maxResults, CFErrorRef* error)
{
	// Records always carry every attribute, so the requested set is a hint.
	(void) returnAttributeOrList;

	if (!isA(node, ODNodeGetTypeID()) || recordTypeOrList == NULL)
	{
		setError(error, kODErrorRecordParameterError);
		return NULL;
	}

	struct __ODQuery* query = createInstance(allocator, &queryTypeID, sizeof(struct __ODQuery));
	if (query == NULL)
	{
		setError(error, kODErrorRecordParameterError);
		return NULL;
	}

	CFArrayRef values = copyAsArray(queryValueOrList);
	CFMutableArrayRef strings = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
	for (CFIndex i = 0; i < CFArrayGetCount(values); i++)
	{
		CFStringRef value = copyQueryValue(CFArrayGetValueAtIndex(values, i));
		if (value != NULL)
		{
			CFArrayAppendValue(strings, value);
			CFRelease(value);
		}
	}
	CFRelease(values);

	query->node = (ODNodeRef) CFRetain(node);
	query->recordTypes = copyAsArray(recordTypeOrList);
	query->attribute = isA(attribute, CFStringGetTypeID()) ? CFStringCreateCopy(kCFAllocatorDefault, attribute) : NULL;
	query->matchType = matchType;
	// DirectoryService callers list every record of a type as a lookup of this name (kDSRecordsAll).
	if ((matchType & ~MATCH_INSENSITIVE_BIT) == kODMatchEqualTo && query->attribute != NULL
		&& CFEqual(query->attribute, kODAttributeTypeRecordName)
		&& CFArrayContainsValue(strings, CFRangeMake(0, CFArrayGetCount(strings)), CFSTR("dsRecordsAll")))
		query->matchType = kODMatchAny;
	query->values = strings;
	query->maxResults = maxResults;

	clearError(error);
	return query;
}

ODQueryRef ODQueryCreateWithNodeType(CFAllocatorRef allocator, ODNodeType nodeType, CFTypeRef recordTypeOrList, ODAttributeType attribute,
	ODMatchType matchType, CFTypeRef queryValueOrList, CFTypeRef returnAttributeOrList, CFIndex maxResults, CFErrorRef* error)
{
	ODNodeRef node = ODNodeCreateWithNodeType(allocator, NULL, nodeType, error);
	if (node == NULL)
		return NULL;

	ODQueryRef query = ODQueryCreateWithNode(allocator, node, recordTypeOrList, attribute, matchType,
			queryValueOrList, returnAttributeOrList, maxResults, error);
	CFRelease(node);
	return query;
}

static bool valueMatches(CFStringRef value, CFStringRef wanted, ODMatchType matchType, bool caseInsensitive)
{
	CFStringCompareFlags flags = caseInsensitive ? kCFCompareCaseInsensitive : 0;
	CFRange all = CFRangeMake(0, CFStringGetLength(value));

	switch (matchType & ~MATCH_INSENSITIVE_BIT)
	{
		case kODMatchEqualTo:
			return CFStringCompare(value, wanted, flags) == kCFCompareEqualTo;
		case kODMatchBeginsWith:
			return CFStringFindWithOptions(value, wanted, all, flags | kCFCompareAnchored, NULL);
		case kODMatchEndsWith:
			return CFStringFindWithOptions(value, wanted, all, flags | kCFCompareAnchored | kCFCompareBackwards, NULL);
		case kODMatchContains:
			return CFStringFindWithOptions(value, wanted, all, flags, NULL);
		default:
			return false;
	}
}

static bool recordMatches(ODQueryRef query, ODRecordRef record)
{
	if (query->matchType == kODMatchAny)
		return true;
	if (query->attribute == NULL)
		return false;

	pthread_mutex_lock(&recordLock);
	CFArrayRef values = CFDictionaryGetValue(record->attributes, query->attribute);
	if (values != NULL)
		CFRetain(values);
	pthread_mutex_unlock(&recordLock);
	if (values == NULL)
		return false;

	// Record names compare without regard to case, as their schema says.
	bool caseInsensitive = (query->matchType & MATCH_INSENSITIVE_BIT) != 0
		|| CFEqual(query->attribute, kODAttributeTypeRecordName);

	bool matched = false;
	for (CFIndex i = 0; i < CFArrayGetCount(values) && !matched; i++)
	{
		for (CFIndex j = 0; j < CFArrayGetCount(query->values) && !matched; j++)
		{
			matched = valueMatches(CFArrayGetValueAtIndex(values, i), CFArrayGetValueAtIndex(query->values, j),
					query->matchType, caseInsensitive);
		}
	}
	CFRelease(values);
	return matched;
}

CFArrayRef ODQueryCopyResults(ODQueryRef query, bool allowPartialResults, CFErrorRef* error)
{
	// Results are computed synchronously, so they are always complete.
	(void) allowPartialResults;

	if (!isA(query, ODQueryGetTypeID()))
	{
		setError(error, kODErrorRecordParameterError);
		return NULL;
	}

	bool anySupported = false;
	CFMutableArrayRef results = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);

	for (CFIndex t = 0; t < CFArrayGetCount(query->recordTypes); t++)
	{
		CFTypeRef recordType = CFArrayGetValueAtIndex(query->recordTypes, t);
		if (!isSupportedRecordType(recordType))
			continue;
		anySupported = true;

		CFArrayRef candidates;
		if ((query->matchType & ~MATCH_INSENSITIVE_BIT) == kODMatchEqualTo && query->attribute != NULL
			&& CFEqual(query->attribute, kODAttributeTypeRecordName))
		{
			// Direct lookups instead of enumerating every account
			CFMutableArrayRef named = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
			for (CFIndex i = 0; i < CFArrayGetCount(query->values); i++)
				appendRecord(named, copyRecordNamed(recordType, CFArrayGetValueAtIndex(query->values, i)));
			candidates = named;
		}
		else
			candidates = copyAllRecords(recordType);

		for (CFIndex i = 0; i < CFArrayGetCount(candidates); i++)
		{
			if (query->maxResults > 0 && CFArrayGetCount(results) >= query->maxResults)
				break;

			ODRecordRef record = (ODRecordRef) CFArrayGetValueAtIndex(candidates, i);
			if (recordMatches(query, record))
				CFArrayAppendValue(results, record);
		}
		CFRelease(candidates);
	}

	if (!anySupported)
	{
		CFRelease(results);
		setError(error, kODErrorRecordAttributeUnknownType);
		return NULL;
	}

	clearError(error);
	return results;
}

#pragma mark - Asynchronous queries

// Protects the callback, its context and the queue of every query
static pthread_mutex_t queryLock = PTHREAD_MUTEX_INITIALIZER;

void ODQuerySetCallback(ODQueryRef query, ODQueryCallback callback, void* userInfo)
{
	if (!isA(query, ODQueryGetTypeID()))
		return;

	pthread_mutex_lock(&queryLock);
	query->callback = callback;
	query->callbackInfo = userInfo;
	pthread_mutex_unlock(&queryLock);
}

// Runs on the query's queue: delivers all results in one call, then the completion call
// (NULL results and NULL error) or, if the query failed, a single call carrying the error.
// Does nothing if the query was detached from the queue or given another one meanwhile.
static void deliverResults(ODQueryRef query, dispatch_queue_t queue)
{
	CFErrorRef error = NULL;
	CFArrayRef results = ODQueryCopyResults(query, false, &error);

	for (int phase = 0; phase < 2; phase++)
	{
		pthread_mutex_lock(&queryLock);
		ODQueryCallback callback = query->callback;
		void* info = query->callbackInfo;
		bool attached = (query->queue == queue);
		pthread_mutex_unlock(&queryLock);

		if (!attached || callback == NULL)
			break;

		if (phase == 0)
		{
			if (results == NULL)
			{
				callback(query, NULL, error, info);
				break;
			}
			if (CFArrayGetCount(results) > 0)
				callback(query, results, NULL, info);
		}
		else
			callback(query, NULL, NULL, info);
	}

	if (results != NULL)
		CFRelease(results);
	if (error != NULL)
		CFRelease(error);
}

void ODQuerySetDispatchQueue(ODQueryRef query, dispatch_queue_t queue)
{
	if (!isA(query, ODQueryGetTypeID()))
		return;

	if (queue != NULL)
		dispatch_retain(queue);

	pthread_mutex_lock(&queryLock);
	dispatch_queue_t previous = query->queue;
	query->queue = queue;
	pthread_mutex_unlock(&queryLock);

	if (previous != NULL)
		dispatch_release(previous);

	if (queue != NULL)
	{
		// The block keeps the query alive until it has run
		CFRetain(query);
		dispatch_async(queue, ^{
			deliverResults(query, queue);
			CFRelease(query);
		});
	}
}
