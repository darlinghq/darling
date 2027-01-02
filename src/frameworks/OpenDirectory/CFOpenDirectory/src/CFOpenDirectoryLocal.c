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
 node with accounts, "/Local/Default". Its users and groups are those of the
 flat files, which Libinfo reads (getpwnam_r(), getgrnam_r() and their
 enumerators) and whose UUIDs come from the membership API, and the records
 that were created through this API, which are property lists of their own
 (od_dslocal.h). "/Search" is the search node and, with nothing else
 configured, finds exactly what the local node holds. "/Configure" lists the
 standard types of records and attributes.

 Records are snapshots taken when the record is copied. A change is written
 at once, by the process that asks for it: creating, deleting and most changes
 need an effective uid of 0. Password hashes are never stored in a record or
 returned as an attribute; ODRecordVerifyPassword() asks Libinfo again.
*/

#include "../include/generated-stubs.h"
#include <CFOpenDirectory/CFOpenDirectoryPriv.h>
#include <CFOpenDirectory/CFOpenDirectoryConstants.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreFoundation/CFRuntime.h>
#include <dispatch/dispatch.h>
#include "od_config.h"
#include "od_dslocal.h"
#include "od_passwd_file.h"

#include <errno.h>
#include <grp.h>
#include <membership.h>
#include <pthread.h>
#include <pwd.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysctl.h>
#include <unistd.h>
#include <uuid/uuid.h>

const CFStringRef kODErrorDomainFramework = CFSTR("com.apple.OpenDirectory");

#define LOCAL_NODE_NAME CFSTR("/Local/Default")
// Has no records, only the local node as its subnode
#define LOCAL_PARENT_NODE_NAME CFSTR("/Local")
#define SEARCH_NODE_NAME CFSTR("/Search")
#define CONFIG_NODE_NAME CFSTR("/Configure")
// Records of the configuration node for the kinds of nodes there are; the C API has no constant for the type.
#define RECORD_TYPE_PLUGINS CFSTR("dsRecTypeStandard:Plugins")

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
	// UniqueID of a user of the flat files, -1 for other records
	long long uid;
	// a record of od_dslocal.h, not an account of the flat files
	bool stored;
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

static void clearError(CFErrorRef* error)
{
	if (error != NULL)
		*error = NULL;
}

static CFStringRef createString(const char* s)
{
	return CFStringCreateWithCString(kCFAllocatorDefault, s, kCFStringEncodingUTF8);
}

// Returns a malloc'ed UTF-8 copy of the string
static char* copyCString(CFStringRef s)
{
	if (!isA(s, CFStringGetTypeID()))
		return NULL;

	CFIndex max = CFStringGetMaximumSizeForEncoding(CFStringGetLength(s), kCFStringEncodingUTF8) + 1;
	char* buffer = malloc(max);
	if (buffer != NULL && !CFStringGetCString(s, buffer, max, kCFStringEncodingUTF8))
	{
		free(buffer);
		buffer = NULL;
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

// Wraps a single value in an array; arrays are copied
static CFArrayRef copyAsArray(CFTypeRef valueOrList)
{
	if (valueOrList == NULL)
		return CFArrayCreate(kCFAllocatorDefault, NULL, 0, &kCFTypeArrayCallBacks);
	if (CFGetTypeID(valueOrList) == CFArrayGetTypeID())
		return CFArrayCreateCopy(kCFAllocatorDefault, valueOrList);
	return CFArrayCreate(kCFAllocatorDefault, &valueOrList, 1, &kCFTypeArrayCallBacks);
}

static bool isRecordType(CFTypeRef type, CFStringRef wanted)
{
	return isA(type, CFStringGetTypeID()) && CFEqual(type, wanted);
}

static bool isSupportedRecordType(CFTypeRef type)
{
	return isRecordType(type, kODRecordTypeUsers) || isRecordType(type, kODRecordTypeGroups);
}

// What a record is and where can't be changed
static bool isImmutableAttribute(CFStringRef attribute)
{
	return CFEqual(attribute, kODAttributeTypeRecordType) || CFEqual(attribute, kODAttributeTypeMetaNodeLocation);
}

// Only for a supported type
static enum odds_type storedType(CFTypeRef recordType)
{
	return isRecordType(recordType, kODRecordTypeUsers) ? ODDS_USERS : ODDS_GROUPS;
}

static ODRecordRef createRecordAt(CFStringRef location, CFStringRef recordType, CFMutableDictionaryRef attributes, CFStringRef name)
{
	struct __ODRecord* record = createInstance(kCFAllocatorDefault, &recordTypeID, sizeof(struct __ODRecord));
	if (record == NULL)
		return NULL;

	addValue(attributes, kODAttributeTypeRecordType, CFStringCreateCopy(kCFAllocatorDefault, recordType));
	addValue(attributes, kODAttributeTypeMetaNodeLocation, CFStringCreateCopy(kCFAllocatorDefault, location));

	record->uid = -1;
	record->recordType = CFStringCreateCopy(kCFAllocatorDefault, recordType);
	record->recordName = name != NULL ? CFStringCreateCopy(kCFAllocatorDefault, name) : NULL;
	record->attributes = CFDictionaryCreateCopy(kCFAllocatorDefault, attributes);
	return record;
}

static ODRecordRef createRecord(CFStringRef recordType, CFMutableDictionaryRef attributes, const char* name)
{
	CFStringRef recordName = createString(name);
	// Records found through the search node also live in the local node.
	ODRecordRef record = createRecordAt(LOCAL_NODE_NAME, recordType, attributes, recordName);
	if (recordName != NULL)
		CFRelease(recordName);
	return record;
}

// A record of od_dslocal.h; stored are its attributes
static ODRecordRef createStoredRecord(CFStringRef recordType, CFDictionaryRef stored)
{
	CFArrayRef names = CFDictionaryGetValue(stored, kODAttributeTypeRecordName);
	CFMutableDictionaryRef attributes = CFDictionaryCreateMutableCopy(kCFAllocatorDefault, 0, stored);
	ODRecordRef record = createRecordAt(LOCAL_NODE_NAME, recordType, attributes, CFArrayGetValueAtIndex(names, 0));

	CFRelease(attributes);
	if (record != NULL)
		record->stored = true;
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

// Libinfo enumerates the stored records as well. They come from od_dslocal.h instead, with all their attributes.
static bool isFlat(CFSetRef flatNames, const char* name)
{
	CFStringRef string = createString(name);
	bool flat = string != NULL && CFSetContainsValue(flatNames, string);
	if (string != NULL)
		CFRelease(string);
	return flat;
}

// The accounts of the flat files, in the order Libinfo enumerates them
static CFMutableArrayRef copyFlatRecords(CFTypeRef recordType)
{
	CFMutableArrayRef records = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
	CFSetRef names = odds_copy_flat_names(storedType(recordType));

	pthread_mutex_lock(&enumerationLock);
	if (isRecordType(recordType, kODRecordTypeUsers))
	{
		struct passwd* pw;
		setpwent();
		while ((pw = getpwent()) != NULL)
		{
			if (isFlat(names, pw->pw_name))
				appendRecord(records, createUserRecord(pw));
		}
		endpwent();
	}
	else if (isRecordType(recordType, kODRecordTypeGroups))
	{
		struct group* gr;
		setgrent();
		while ((gr = getgrent()) != NULL)
		{
			if (isFlat(names, gr->gr_name))
				appendRecord(records, createGroupRecord(gr));
		}
		endgrent();
	}
	pthread_mutex_unlock(&enumerationLock);

	CFRelease(names);
	return records;
}

// All records of the type: first the accounts of the flat files
static CFArrayRef copyAllRecords(CFTypeRef recordType)
{
	CFMutableArrayRef records = copyFlatRecords(recordType);
	CFArrayRef stored = odds_copy_all_records(storedType(recordType));

	for (CFIndex i = 0; i < CFArrayGetCount(stored); i++)
		appendRecord(records, createStoredRecord(recordType, CFArrayGetValueAtIndex(stored, i)));
	CFRelease(stored);
	return records;
}

// Record names are matched without regard to case, as the directory schema
// defines for them; this finds "Admin" when the account is "admin".
static ODRecordRef copyRecordIgnoringCase(CFTypeRef recordType, CFStringRef name)
{
	CFArrayRef all = copyFlatRecords(recordType);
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

static ODRecordRef copyStoredRecord(CFTypeRef recordType, CFStringRef name)
{
	CFDictionaryRef stored = odds_copy_record(storedType(recordType), name);
	ODRecordRef record = stored != NULL ? createStoredRecord(recordType, stored) : NULL;

	if (stored != NULL)
		CFRelease(stored);
	return record;
}

static ODRecordRef copyRecordNamed(CFTypeRef recordType, CFStringRef name)
{
	char* cname = copyCString(name);
	ODRecordRef record = NULL;
	size_t size = 4096;

	if (cname == NULL)
		return NULL;

	bool flat = odds_is_flat_account(storedType(recordType), name);
	while (flat)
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
		record = copyStoredRecord(recordType, name);
	if (record == NULL)
		record = copyRecordIgnoringCase(recordType, name);
	return record;
}

#pragma mark - Session

ODSessionRef ODSessionCreate(CFAllocatorRef allocator, CFDictionaryRef options, CFErrorRef* error)
{
	// Another computer's directory can't be reached. Using this one's instead would change the wrong accounts.
	if (options != NULL && isA(options, CFDictionaryGetTypeID()) && CFDictionaryContainsKey(options, kODSessionProxyAddress))
	{
		setError(error, kODErrorSessionProxyIPUnreachable);
		return NULL;
	}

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

bool ODSessionNodeNameIsLocal(ODSessionRef session, CFStringRef nodename)
{
	(void) session;
	return isA(nodename, CFStringGetTypeID())
		&& (CFEqual(nodename, CFSTR("/Local")) || CFStringHasPrefix(nodename, CFSTR("/Local/")));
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
		const CFStringRef names[] = { LOCAL_NODE_NAME, SEARCH_NODE_NAME, CONFIG_NODE_NAME, LOCAL_PARENT_NODE_NAME };
		for (int i = 0; i < 4; i++)
		{
			if (CFEqual(nodeName, names[i]))
			{
				clearError(error);
				return createNode(allocator, names[i]);
			}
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

static bool isLocalNode(ODNodeRef node)
{
	return CFEqual(node->name, LOCAL_NODE_NAME);
}

static bool isSearchNode(ODNodeRef node)
{
	return CFEqual(node->name, SEARCH_NODE_NAME);
}

static bool isConfigNode(ODNodeRef node)
{
	return CFEqual(node->name, CONFIG_NODE_NAME);
}

// The record types of the configuration node
static bool isConfigRecordType(CFTypeRef type)
{
	return isRecordType(type, kODRecordTypeAttributeTypes) || isRecordType(type, kODRecordTypeRecordTypes)
		|| isRecordType(type, RECORD_TYPE_PLUGINS);
}

static bool nodeHasRecordType(ODNodeRef node, CFTypeRef type)
{
	return isConfigNode(node) ? isConfigRecordType(type) : (isLocalNode(node) || isSearchNode(node)) && isSupportedRecordType(type);
}

// A standard type of which the node merely has no records is no error for a caller that looks for some.
static bool nodeKnowsRecordType(ODNodeRef node, CFTypeRef type)
{
	if (nodeHasRecordType(node, type))
		return true;

	CFArrayRef types = odconfig_copy_record_types();
	bool known = CFArrayContainsValue(types, CFRangeMake(0, CFArrayGetCount(types)), type);
	CFRelease(types);
	return known;
}

// All records of a type of the configuration node; a type of attributes or records is just a name.
static CFArrayRef copyConfigRecords(CFTypeRef recordType)
{
	CFMutableArrayRef records = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
	const void* plugins[] = { CFSTR("Local") };
	bool isPlugin = isRecordType(recordType, RECORD_TYPE_PLUGINS);
	CFArrayRef names = isPlugin ? CFArrayCreate(kCFAllocatorDefault, plugins, 1, &kCFTypeArrayCallBacks)
			: isRecordType(recordType, kODRecordTypeAttributeTypes) ? odconfig_copy_attribute_types()
			: odconfig_copy_record_types();

	for (CFIndex i = 0; i < CFArrayGetCount(names); i++)
	{
		CFStringRef name = CFArrayGetValueAtIndex(names, i);
		CFMutableDictionaryRef attributes = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
				&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		addValue(attributes, kODAttributeTypeRecordName, CFRetain(name));
		if (isPlugin)
		{
			addValue(attributes, kODAttributeTypeFullName, CFRetain(name));
			addValue(attributes, kODAttributeTypeFunctionalState, CFSTR("Active"));
		}
		appendRecord(records, createRecordAt(CONFIG_NODE_NAME, recordType, attributes, name));
		CFRelease(attributes);
	}
	CFRelease(names);
	return records;
}

static ODRecordRef copyConfigRecordNamed(CFTypeRef recordType, CFStringRef name)
{
	CFArrayRef records = copyConfigRecords(recordType);
	ODRecordRef found = NULL;

	for (CFIndex i = 0; i < CFArrayGetCount(records) && found == NULL; i++)
	{
		ODRecordRef record = (ODRecordRef) CFArrayGetValueAtIndex(records, i);
		if (CFStringCompare(record->recordName, name, kCFCompareCaseInsensitive) == kCFCompareEqualTo)
			found = (ODRecordRef) CFRetain(record);
	}
	CFRelease(records);
	return found;
}

static ODRecordRef copyNodeRecordNamed(ODNodeRef node, CFTypeRef recordType, CFStringRef name)
{
	return isConfigNode(node) ? copyConfigRecordNamed(recordType, name) : copyRecordNamed(recordType, name);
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
	const void* configTypes[] = { kODRecordTypeAttributeTypes, RECORD_TYPE_PLUGINS, kODRecordTypeRecordTypes };

	if (!isA(node, ODNodeGetTypeID()))
	{
		setError(error, kODErrorRecordParameterError);
		return NULL;
	}

	clearError(error);
	if (isConfigNode(node))
		return CFArrayCreate(kCFAllocatorDefault, configTypes, 3, &kCFTypeArrayCallBacks);
	return CFArrayCreate(kCFAllocatorDefault, types, isLocalNode(node) || isSearchNode(node) ? 2 : 0, &kCFTypeArrayCallBacks);
}

CFArrayRef ODNodeCopySupportedAttributes(ODNodeRef node, ODRecordType recordType, CFErrorRef* error)
{
	if (!isA(node, ODNodeGetTypeID()))
	{
		setError(error, kODErrorRecordParameterError);
		return NULL;
	}
	if (recordType != NULL && !nodeHasRecordType(node, recordType))
	{
		setError(error, kODErrorRecordInvalidType);
		return NULL;
	}

	// A record takes any attribute; these are the standard ones.
	clearError(error);
	return odconfig_copy_attribute_types();
}

static void addList(CFMutableDictionaryRef details, CFStringRef attribute, const void** values, CFIndex count)
{
	CFArrayRef list = CFArrayCreate(kCFAllocatorDefault, values, count, &kCFTypeArrayCallBacks);
	CFDictionarySetValue(details, attribute, list);
	CFRelease(list);
}

CFDictionaryRef ODNodeCopyDetails(ODNodeRef node, CFArrayRef keys, CFErrorRef* error)
{
	if (!isA(node, ODNodeGetTypeID()) || (keys != NULL && !isA(keys, CFArrayGetTypeID())))
	{
		setError(error, kODErrorRecordParameterError);
		return NULL;
	}

	bool local = isLocalNode(node);
	bool localParent = CFEqual(node->name, LOCAL_PARENT_NODE_NAME);
	CFMutableDictionaryRef details = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	// The path has one value for each of its parts, the last one is what the node is called.
	const void* localPath[] = { CFSTR("Local"), CFSTR("Default") };
	const void* path[] = { isConfigNode(node) ? CFSTR("Configure") : localParent ? CFSTR("Local") : CFSTR("Search") };
	const void* access[] = { local ? CFSTR("ReadWrite") : CFSTR("ReadOnly") };
	const void* trust[] = { CFSTR("FullTrust"), CFSTR("Anonymous") };

	addList(details, kODAttributeTypeNodePath, local ? localPath : path, local ? 2 : 1);
	addList(details, kODAttributeTypeFullName, local ? &localPath[1] : path, 1);
	addList(details, kODAttributeTypeReadOnlyNode, access, 1);
	addList(details, kODAttributeTypeTrustInformation, local || localParent ? trust : &trust[1],
			local || localParent ? 2 : 1);
	if (isSearchNode(node))
	{
		const void* search[] = { LOCAL_NODE_NAME };
		const void* policy[] = { kODAttributeTypeAutomaticSearchPath };
		addList(details, kODAttributeTypeSearchPath, search, 1);
		addList(details, kODAttributeTypeCustomSearchPath, search, 1);
		addList(details, kODAttributeTypeLocalOnlySearchPath, search, 1);
		addList(details, kODAttributeTypeAutomaticSearchPath, search, 1);
		addList(details, kODAttributeTypeSearchPolicy, policy, 1);
	}
	else if (localParent)
		addList(details, kODAttributeTypeSubNodes, &localPath[1], 1);
	else
	{
		CFArrayRef types = ODNodeCopySupportedRecordTypes(node, NULL);
		CFDictionarySetValue(details, kODAttributeTypeRecordType, types);
		CFRelease(types);
	}
	if (isConfigNode(node))
	{
		char version[32] = "";
		size_t size = sizeof(version);
		if (sysctlbyname("kern.osproductversion", version, &size, NULL, 0) == 0 && version[0] != '\0')
		{
			CFStringRef string = createString(version);
			addList(details, kODAttributeTypeOperatingSystemVersion, (const void**) &string, 1);
			CFRelease(string);
		}
	}

	CFRange all = CFRangeMake(0, keys != NULL ? CFArrayGetCount(keys) : 0);
	if (keys != NULL && !CFArrayContainsValue(keys, all, kODAttributeTypeAllAttributes)
		&& !CFArrayContainsValue(keys, all, kODAttributeTypeStandardOnly))
	{
		CFMutableDictionaryRef wanted = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
				&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		for (CFIndex i = 0; i < all.length; i++)
		{
			CFTypeRef key = CFArrayGetValueAtIndex(keys, i);
			CFTypeRef values = CFDictionaryGetValue(details, key);
			if (values != NULL)
				CFDictionarySetValue(wanted, key, values);
		}
		CFRelease(details);
		details = wanted;
	}

	clearError(error);
	return details;
}

CFDataRef ODNodeCustomCall(ODNodeRef node, CFIndex customCode, CFDataRef data, CFErrorRef* error)
{
	(void) customCode;
	(void) data;

	// Custom calls are defined by the plug-in of a node; the nodes here have none.
	setError(error, isA(node, ODNodeGetTypeID()) ? kODErrorPluginOperationNotSupported : kODErrorRecordParameterError);
	return NULL;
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
	if (!nodeKnowsRecordType(node, recordType))
	{
		setError(error, kODErrorRecordAttributeUnknownType);
		return NULL;
	}

	// A record that does not exist is not an error.
	clearError(error);
	return !nodeHasRecordType(node, recordType) ? NULL : copyNodeRecordNamed(node, recordType, recordName);
}

// Gives the record of a new account its attributes: a list of values each, the names with the record's own first.
static CFMutableDictionaryRef copyInitialAttributes(CFStringRef recordName, CFDictionaryRef attributeDict)
{
	CFMutableDictionaryRef attributes = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFMutableArrayRef names = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
	CFIndex count = attributeDict != NULL ? CFDictionaryGetCount(attributeDict) : 0;
	const void* keys[count + 1];
	const void* values[count + 1];

	CFArrayAppendValue(names, recordName);
	if (count > 0)
		CFDictionaryGetKeysAndValues(attributeDict, keys, values);
	for (CFIndex i = 0; i < count; i++)
	{
		if (!isA(keys[i], CFStringGetTypeID()))
			continue;

		CFStringRef attribute = odds_standard_attribute(keys[i]);
		CFArrayRef list = copyAsArray(values[i]);
		if (CFEqual(attribute, kODAttributeTypeRecordName))
		{
			for (CFIndex j = 0; j < CFArrayGetCount(list); j++)
			{
				CFTypeRef name = CFArrayGetValueAtIndex(list, j);
				if (!CFArrayContainsValue(names, CFRangeMake(0, CFArrayGetCount(names)), name))
					CFArrayAppendValue(names, name);
			}
		}
		else if (CFArrayGetCount(list) > 0 && !isImmutableAttribute(attribute))
			CFDictionarySetValue(attributes, attribute, list);
		CFRelease(list);
	}
	CFDictionarySetValue(attributes, kODAttributeTypeRecordName, names);
	CFRelease(names);

	if (!CFDictionaryContainsKey(attributes, kODAttributeTypeGUID))
	{
		uuid_t uuid;
		uuid_generate_random(uuid);
		addUUID(attributes, uuid);
	}
	return attributes;
}

ODRecordRef ODNodeCreateRecord(ODNodeRef node, ODRecordType recordType, CFStringRef recordName, CFDictionaryRef attributeDict, CFErrorRef* error)
{
	if (!isA(node, ODNodeGetTypeID()) || !isA(recordName, CFStringGetTypeID())
		|| (attributeDict != NULL && !isA(attributeDict, CFDictionaryGetTypeID())))
	{
		setError(error, kODErrorRecordParameterError);
		return NULL;
	}
	if (!isLocalNode(node))
	{
		setError(error, kODErrorRecordReadOnlyNode);
		return NULL;
	}
	if (!isSupportedRecordType(recordType))
	{
		setError(error, kODErrorRecordInvalidType);
		return NULL;
	}

	CFMutableDictionaryRef attributes = copyInitialAttributes(recordName, attributeDict);
	CFIndex code = odds_create(storedType(recordType), attributes);
	ODRecordRef record = code == 0 ? createStoredRecord(recordType, attributes) : NULL;
	CFRelease(attributes);

	if (code != 0)
		setError(error, code);
	else
		clearError(error);
	return record;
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
	CFArrayRef values = CFDictionaryGetValue(record->attributes, odds_standard_attribute(attribute));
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
		CFTypeRef values = CFDictionaryGetValue(record->attributes, odds_standard_attribute(attribute));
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

// What the flat files have room for: the shell and the parts of the gecos
// field of a user, and the names of the members of a group. Everything else
// of such an account (ids, home directory, password) is not changed through
// the directory API. A stored record takes any attribute.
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

static bool isFlatUserAttribute(CFStringRef attribute)
{
	return isGecosAttribute(attribute) || CFEqual(attribute, kODAttributeTypeUserShell);
}

// Changes of an account of the flat files are made by the account's owner or
// by root.
static bool callerMayChange(ODRecordRef record)
{
	return geteuid() == 0 || record->uid == (long long) geteuid();
}

static bool valueIsStorable(CFStringRef value, bool isPart)
{
	char* text = copyCString(value);
	bool ok = text != NULL && strpbrk(text, ":\n\r") == NULL && !(isPart && strchr(text, ',') != NULL);
	free(text);
	return ok;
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

static void replaceAttributes(ODRecordRef record, CFDictionaryRef attributes)
{
	pthread_mutex_lock(&recordLock);
	CFRelease(record->attributes);
	record->attributes = CFRetain(attributes);
	pthread_mutex_unlock(&recordLock);
}

// Takes over what a fresh copy of the record says
static void refreshRecord(ODRecordRef record, ODRecordRef fresh)
{
	pthread_mutex_lock(&recordLock);
	CFStringRef oldName = record->recordName;
	// ODRecordGetRecordName() has handed out the old one, so it stays unless it is wrong now.
	if (!CFEqual(oldName, fresh->recordName))
		record->recordName = CFRetain(fresh->recordName);
	else
		oldName = NULL;
	pthread_mutex_unlock(&recordLock);
	if (oldName != NULL)
		CFRelease(oldName);
	replaceAttributes(record, fresh->attributes);
}

static CFStringRef copyRecordName(ODRecordRef record)
{
	pthread_mutex_lock(&recordLock);
	CFStringRef name = CFRetain(record->recordName);
	pthread_mutex_unlock(&recordLock);
	return name;
}

static int writeFlatUser(const char* name, CFDictionaryRef attributes, CFStringRef attribute, bool* found)
{
	// master.passwd first: it is what getpwnam() returns to root and what
	// passwd is derived from. A prefix may lack either file.
	static const struct { const char* path; enum odpw_format format; } files[] = {
		{ "/etc/master.passwd", ODPW_MASTER },
		{ "/etc/passwd", ODPW_PASSWD },
	};
	bool isGecos = isGecosAttribute(attribute);
	char* text = isGecos ? copyGecos(attributes) : copyFirstValue(attributes, attribute);
	struct odpw_changes changes = { isGecos ? text : NULL, isGecos ? NULL : text };
	int err = text == NULL ? ENOMEM : 0;

	*found = false;
	for (int i = 0; i < 2 && err == 0; i++)
	{
		bool foundHere = false;
		err = odpw_update_user(files[i].path, files[i].format, name, &changes, &foundHere);
		if (err == ENOENT)
			err = 0;
		*found = *found || foundHere;
	}
	free(text);
	return err;
}

static int writeFlatGroup(const char* name, CFArrayRef members, bool* found)
{
	CFStringRef joined = CFStringCreateByCombiningStrings(kCFAllocatorDefault, members, CFSTR(","));
	char* text = copyCString(joined);
	int err = text != NULL ? odpw_update_group("/etc/group", name, text, found) : ENOMEM;

	free(text);
	CFRelease(joined);
	return err;
}

// Changes an account of the flat files; the record gets the values once they are written.
static CFIndex changeFlatAccount(ODRecordRef record, const struct odds_edit* edit)
{
	bool isUser = isRecordType(record->recordType, kODRecordTypeUsers);
	CFIndex code = 0;

	if (!isUser && !CFEqual(edit->attribute, kODAttributeTypeGroupMembership))
		return kODErrorRecordReadOnlyNode;
	if ((isUser && !isFlatUserAttribute(edit->attribute)) || !callerMayChange(record))
		return kODErrorRecordPermissionError;
	for (CFIndex i = 0; i < CFArrayGetCount(edit->values); i++)
	{
		CFTypeRef value = CFArrayGetValueAtIndex(edit->values, i);
		if (!isA(value, CFStringGetTypeID()))
			return kODErrorRecordParameterError;
		if (edit->operation != ODDS_REMOVE && !valueIsStorable(value, !isUser || isGecosAttribute(edit->attribute)))
			return kODErrorRecordAttributeValueSchemaError;
	}

	// The lock keeps the change of another process from getting lost. It is root's: the owner of an account goes
	// without, as chsh(1) does.
	int lock = geteuid() == 0 ? odds_lock() : -1;
	CFStringRef name = copyRecordName(record);
	ODRecordRef fresh = copyRecordNamed(record->recordType, name);
	if (fresh == NULL || fresh->stored)
		code = kODErrorRecordNoLongerExists;
	else
	{
		CFArrayRef values = odds_copy_edited_values(CFDictionaryGetValue(fresh->attributes, edit->attribute), edit, &code);
		if (values != NULL && isUser && CFArrayGetCount(values) > 1)
			code = kODErrorRecordAttributeValueSchemaError;
		if (code == 0)
		{
			CFMutableDictionaryRef attributes = CFDictionaryCreateMutableCopy(kCFAllocatorDefault, 0, fresh->attributes);
			char* cname = copyCString(name);
			bool found = false;

			if (CFArrayGetCount(values) == 0)
				CFDictionaryRemoveValue(attributes, edit->attribute);
			else
				CFDictionarySetValue(attributes, edit->attribute, values);

			int err = cname == NULL ? ENOMEM : isUser ? writeFlatUser(cname, attributes, edit->attribute, &found)
					: writeFlatGroup(cname, values, &found);
			if (err != 0)
				code = odds_error(err);
			else if (!found)
				code = kODErrorRecordNoLongerExists;
			else
				replaceAttributes(record, attributes);
			free(cname);
			CFRelease(attributes);
		}
		if (values != NULL)
			CFRelease(values);
	}
	if (lock != -1)
		odds_unlock(lock);

	if (fresh != NULL)
		CFRelease(fresh);
	CFRelease(name);
	if (code == 0)
		odds_post_change(storedType(record->recordType));
	return code;
}

// Makes the changes, all of them or none
static CFIndex changeRecord(ODRecordRef record, const struct odds_edit* edits, CFIndex count)
{
	if (!isSupportedRecordType(record->recordType))
		return kODErrorRecordReadOnlyNode;
	if (!record->stored)
	{
		CFIndex code = 0;
		for (CFIndex i = 0; i < count && code == 0; i++)
			code = changeFlatAccount(record, &edits[i]);
		return code;
	}

	CFStringRef name = copyRecordName(record);
	CFDictionaryRef changed = NULL;
	CFIndex code = odds_update(storedType(record->recordType), name, edits, count, &changed);
	CFRelease(name);
	if (code == 0)
	{
		ODRecordRef fresh = createStoredRecord(record->recordType, changed);
		refreshRecord(record, fresh);
		CFRelease(fresh);
		CFRelease(changed);
	}
	return code;
}

static bool changeValues(ODRecordRef record, enum odds_operation operation, CFStringRef attribute, CFTypeRef valueOrValues,
		CFErrorRef* error)
{
	if (!isA(record, ODRecordGetTypeID()) || !isA(attribute, CFStringGetTypeID()) || valueOrValues == NULL)
	{
		setError(error, kODErrorRecordParameterError);
		return false;
	}

	struct odds_edit edit = { operation, odds_standard_attribute(attribute), copyAsArray(valueOrValues) };
	// The type and the place of a record stay as they are; the tools set them along with the rest.
	CFIndex code = isImmutableAttribute(edit.attribute) ? 0 : changeRecord(record, &edit, 1);
	CFRelease(edit.values);

	if (code != 0)
		setError(error, code);
	else
		clearError(error);
	return code == 0;
}

static bool isSingleValue(CFTypeRef value)
{
	return isA(value, CFStringGetTypeID()) || isA(value, CFDataGetTypeID());
}

bool ODRecordSetValue(ODRecordRef record, ODAttributeType attribute, CFTypeRef valueOrValues, CFErrorRef* error)
{
	return changeValues(record, ODDS_SET, attribute, valueOrValues, error);
}

bool ODRecordAddValue(ODRecordRef record, ODAttributeType attribute, CFTypeRef value, CFErrorRef* error)
{
	return changeValues(record, ODDS_ADD, attribute, isSingleValue(value) ? value : NULL, error);
}

bool ODRecordRemoveValue(ODRecordRef record, ODAttributeType attribute, CFTypeRef value, CFErrorRef* error)
{
	return changeValues(record, ODDS_REMOVE, attribute, isSingleValue(value) ? value : NULL, error);
}

// Changes are written when they are made, so what is left is to get the
// current data.
bool ODRecordSynchronize(ODRecordRef record, CFErrorRef* error)
{
	if (!isA(record, ODRecordGetTypeID()))
	{
		setError(error, kODErrorRecordParameterError);
		return false;
	}

	if (isSupportedRecordType(record->recordType))
	{
		CFStringRef name = copyRecordName(record);
		ODRecordRef fresh = copyRecordNamed(record->recordType, name);
		CFRelease(name);
		if (fresh == NULL)
		{
			setError(error, kODErrorRecordNoLongerExists);
			return false;
		}
		refreshRecord(record, fresh);
		CFRelease(fresh);
	}
	clearError(error);
	return true;
}

bool ODRecordDelete(ODRecordRef record, CFErrorRef* error)
{
	CFIndex code;

	if (!isA(record, ODRecordGetTypeID()))
		code = kODErrorRecordParameterError;
	else if (!isSupportedRecordType(record->recordType))
		code = kODErrorRecordReadOnlyNode;
	else if (!record->stored)
		code = kODErrorRecordPermissionError; // the accounts of the system and of the prefix's user stay
	else
	{
		CFStringRef name = copyRecordName(record);
		code = odds_delete(storedType(record->recordType), name);
		CFRelease(name);
	}

	if (code != 0)
		setError(error, code);
	else
		clearError(error);
	return code == 0;
}

// The local node has no password that could be changed: the accounts of a
// prefix have none to log in with, and what is stored is readable for all.
bool ODRecordChangePassword(ODRecordRef record, CFStringRef oldPassword, CFStringRef newPassword, CFErrorRef* error)
{
	(void) oldPassword;
	(void) newPassword;

	setError(error, isA(record, ODRecordGetTypeID()) ? kODErrorCredentialsMethodNotSupported : kODErrorRecordParameterError);
	return false;
}

#pragma mark - Members

static CFTypeRef copyFirst(ODRecordRef record, CFStringRef attribute)
{
	CFArrayRef values = ODRecordCopyValues(record, attribute, NULL);
	CFTypeRef first = values != NULL && CFArrayGetCount(values) > 0 ? CFRetain(CFArrayGetValueAtIndex(values, 0)) : NULL;
	if (values != NULL)
		CFRelease(values);
	return first;
}

static bool recordHasValue(ODRecordRef record, CFStringRef attribute, CFTypeRef value)
{
	CFArrayRef values = ODRecordCopyValues(record, attribute, NULL);
	bool found = false;

	// UUIDs are written in either case
	for (CFIndex i = 0; values != NULL && value != NULL && i < CFArrayGetCount(values) && !found; i++)
	{
		CFTypeRef other = CFArrayGetValueAtIndex(values, i);
		found = isA(other, CFStringGetTypeID()) && CFStringCompare(other, value, kCFCompareCaseInsensitive) == kCFCompareEqualTo;
	}
	if (values != NULL)
		CFRelease(values);
	return found;
}

static bool hasValues(ODRecordRef record, CFStringRef attribute)
{
	CFTypeRef first = copyFirst(record, attribute);
	if (first != NULL)
		CFRelease(first);
	return first != NULL;
}

static bool isMemberType(ODRecordRef member)
{
	return isA(member, ODRecordGetTypeID()) && isSupportedRecordType(member->recordType);
}

// A user is a member by name and by UUID, a group is nested by UUID. A group
// of the flat file has names only.
static bool changeMember(ODRecordRef group, ODRecordRef member, bool add, CFErrorRef* error)
{
	if (!isA(group, ODRecordGetTypeID()) || !isA(member, ODRecordGetTypeID()))
	{
		setError(error, kODErrorRecordParameterError);
		return false;
	}
	if (!isRecordType(group->recordType, kODRecordTypeGroups) || !isMemberType(member))
	{
		setError(error, kODErrorRecordInvalidType);
		return false;
	}

	bool isUser = isRecordType(member->recordType, kODRecordTypeUsers);
	CFStringRef uuidAttribute = isUser ? kODAttributeTypeGroupMembers : kODAttributeTypeNestedGroups;
	CFStringRef name = copyRecordName(member);
	CFTypeRef uuid = copyFirst(member, kODAttributeTypeGUID);
	struct odds_edit edits[2];
	CFIndex count = 0, code = 0;
	bool useName = isUser, useUUID = group->stored || !isUser;

	ODRecordSynchronize(group, NULL);
	if (add && isUser && group->stored)
	{
		// A group that is kept in one of the two forms stays in it.
		bool names = hasValues(group, kODAttributeTypeGroupMembership);
		bool uuids = hasValues(group, kODAttributeTypeGroupMembers);
		useUUID = uuids || !names;
		useName = names || !uuids;
	}
	if (useUUID && uuid != NULL && recordHasValue(group, uuidAttribute, uuid) != add)
		edits[count++] = (struct odds_edit) { add ? ODDS_ADD : ODDS_REMOVE, uuidAttribute, copyAsArray(uuid) };
	if (useName && recordHasValue(group, kODAttributeTypeGroupMembership, name) != add)
		edits[count++] = (struct odds_edit) { add ? ODDS_ADD : ODDS_REMOVE, kODAttributeTypeGroupMembership, copyAsArray(name) };

	// A member that is there already, or isn't one, needs no change, but it does need the right to make it.
	if (count > 0)
		code = changeRecord(group, edits, count);
	else if (geteuid() != 0)
		code = kODErrorRecordPermissionError;

	for (CFIndex i = 0; i < count; i++)
		CFRelease(edits[i].values);
	CFRelease(name);
	if (uuid != NULL)
		CFRelease(uuid);
	if (code != 0)
		setError(error, code);
	else
		clearError(error);
	return code == 0;
}

bool ODRecordAddMember(ODRecordRef group, ODRecordRef member, CFErrorRef* error)
{
	return changeMember(group, member, true, error);
}

bool ODRecordRemoveMember(ODRecordRef group, ODRecordRef member, CFErrorRef* error)
{
	return changeMember(group, member, false, error);
}

// Libinfo resolves the groups of a user, nested ones included.
static bool userIsInGroup(const char* name, gid_t primary, gid_t group)
{
	int size = 32;

	// Every user is in these two: "Group membership calculated by system", says their comment on macOS, and
	// `dseditgroup -o checkmember` finds any account in them.
	if (group == 12 /* everyone */ || group == 61 /* localaccounts */)
		return true;

	for (;;)
	{
		int* groups = malloc(size * sizeof(int));
		int count = size;
		bool found = false;

		if (groups == NULL)
			return false;
		int result = getgrouplist(name, (int) primary, groups, &count);
		for (int i = 0; i < count && i < size && !found; i++)
			found = (gid_t) groups[i] == group;
		free(groups);
		if (found || result == 0 || size >= 65536)
			return found;
		size *= 2;
	}
}

static bool copyNumber(ODRecordRef record, CFStringRef attribute, id_t* number)
{
	CFTypeRef value = copyFirst(record, attribute);
	char* text = copyCString(value);
	char* end = NULL;

	if (text != NULL)
		*number = (id_t) strtoll(text, &end, 10);
	bool ok = text != NULL && end != text && *end == '\0';
	free(text);
	if (value != NULL)
		CFRelease(value);
	return ok;
}

bool ODRecordContainsMember(ODRecordRef group, ODRecordRef member, CFErrorRef* error)
{
	if (!isA(group, ODRecordGetTypeID()) || !isA(member, ODRecordGetTypeID()))
	{
		setError(error, kODErrorRecordParameterError);
		return false;
	}
	if (!isRecordType(group->recordType, kODRecordTypeGroups) || !isMemberType(member))
	{
		setError(error, kODErrorRecordInvalidType);
		return false;
	}

	bool found = false;
	id_t gid;
	if (isRecordType(member->recordType, kODRecordTypeGroups))
	{
		CFTypeRef uuid = copyFirst(member, kODAttributeTypeGUID);
		found = uuid != NULL && recordHasValue(group, kODAttributeTypeNestedGroups, uuid);
		if (uuid != NULL)
			CFRelease(uuid);
	}
	else if (copyNumber(group, kODAttributeTypePrimaryGroupID, &gid))
	{
		CFStringRef name = copyRecordName(member);
		char* cname = copyCString(name);
		id_t primary = (id_t) -1;

		copyNumber(member, kODAttributeTypePrimaryGroupID, &primary);
		found = cname != NULL && userIsInGroup(cname, primary, gid);
		free(cname);
		CFRelease(name);
	}

	clearError(error);
	return found;
}

bool ODRecordContainsMemberRefresh(ODRecordRef group, ODRecordRef member, CFErrorRef* error)
{
	// Nothing about members is remembered from one call to the next.
	return ODRecordContainsMember(group, member, error);
}

#pragma mark - Credentials

// The local node takes the account's own credentials. An account without a
// usable password (as the accounts of a Darling prefix are) is accepted for the
// user it belongs to and for root, since a process that runs as that user can
// already change the account's files.
static bool checkCredentials(CFStringRef username, CFStringRef password, CFErrorRef* error)
{
	if (!isA(username, CFStringGetTypeID()) || !isA(password, CFStringGetTypeID()))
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

// Credentials don't give a caller more rights than it has: what it changes, it writes itself.
bool ODRecordSetNodeCredentials(ODRecordRef record, CFStringRef username, CFStringRef password, CFErrorRef* error)
{
	return checkCredentials(isA(record, ODRecordGetTypeID()) ? username : NULL, password, error);
}

bool ODNodeSetCredentials(ODNodeRef node, ODRecordType recordType, CFStringRef recordName, CFStringRef password, CFErrorRef* error)
{
	if (recordType != NULL && !isRecordType(recordType, kODRecordTypeUsers))
	{
		setError(error, kODErrorCredentialsParameterError);
		return false;
	}
	return checkCredentials(isA(node, ODNodeGetTypeID()) ? recordName : NULL, password, error);
}

static bool refuseMethod(ODNodeRef node, CFArrayRef* outItems, ODContextRef* context, CFErrorRef* error)
{
	if (outItems != NULL)
		*outItems = NULL;
	if (context != NULL)
		*context = NULL;
	setError(error, isA(node, ODNodeGetTypeID()) ? kODErrorCredentialsMethodNotSupported : kODErrorCredentialsParameterError);
	return false;
}

bool ODNodeSetCredentialsExtended(ODNodeRef node, ODRecordType recordType, ODAuthenticationType authType, CFArrayRef authItems,
	CFArrayRef* outAuthItems, ODContextRef* outContext, CFErrorRef* error)
{
	(void) recordType;
	(void) authType;
	(void) authItems;
	return refuseMethod(node, outAuthItems, outContext, error);
}

bool ODNodeVerifyCredentialsExtended(ODNodeRef node, ODRecordType recordType, ODAuthenticationType authType, CFArrayRef authItems,
	CFArrayRef* outAuthItems, ODContextRef* outContext, CFErrorRef* error)
{
	(void) recordType;
	(void) authType;
	(void) authItems;
	return refuseMethod(node, outAuthItems, outContext, error);
}

#pragma mark - Query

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

// DirectoryService passes its names for "all records" (kDSRecordsAll and the two it keeps for old programs) and
// "all types" (kDSStdRecordTypeAll) on to the node.
static bool asksForAllRecords(ODQueryRef query)
{
	if (query->matchType == kODMatchAny)
		return true;
	if (query->attribute == NULL || !CFEqual(odds_standard_attribute(query->attribute), kODAttributeTypeRecordName))
		return false;

	CFRange all = CFRangeMake(0, CFArrayGetCount(query->values));
	return CFArrayContainsValue(query->values, all, CFSTR("dsRecordsAll"))
		|| CFArrayContainsValue(query->values, all, CFSTR("dsRecordsStandardAll"))
		|| CFArrayContainsValue(query->values, all, CFSTR("dsRecordsNativeAll"));
}

static CFArrayRef copyQueriedTypes(ODQueryRef query)
{
	CFRange all = CFRangeMake(0, CFArrayGetCount(query->recordTypes));
	if (CFArrayContainsValue(query->recordTypes, all, CFSTR("dsRecTypeStandard:All")))
		return ODNodeCopySupportedRecordTypes(query->node, NULL);
	return CFRetain(query->recordTypes);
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
	if (query->attribute == NULL)
		return false;

	pthread_mutex_lock(&recordLock);
	CFArrayRef values = CFDictionaryGetValue(record->attributes, odds_standard_attribute(query->attribute));
	if (values != NULL)
		CFRetain(values);
	pthread_mutex_unlock(&recordLock);
	if (values == NULL)
		return false;

	// Record names compare without regard to case, as their schema says.
	bool caseInsensitive = (query->matchType & MATCH_INSENSITIVE_BIT) != 0
		|| CFEqual(odds_standard_attribute(query->attribute), kODAttributeTypeRecordName);

	bool matched = false;
	for (CFIndex i = 0; i < CFArrayGetCount(values) && !matched; i++)
	{
		for (CFIndex j = 0; j < CFArrayGetCount(query->values) && !matched; j++)
		{
			CFTypeRef value = CFArrayGetValueAtIndex(values, i);
			matched = isA(value, CFStringGetTypeID())
				&& valueMatches(value, CFArrayGetValueAtIndex(query->values, j), query->matchType, caseInsensitive);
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
	bool allRecords = asksForAllRecords(query);
	CFArrayRef recordTypes = copyQueriedTypes(query);
	CFMutableArrayRef results = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);

	for (CFIndex t = 0; t < CFArrayGetCount(recordTypes); t++)
	{
		CFTypeRef recordType = CFArrayGetValueAtIndex(recordTypes, t);
		if (!nodeKnowsRecordType(query->node, recordType))
			continue;
		anySupported = true;
		if (!nodeHasRecordType(query->node, recordType))
			continue;

		CFArrayRef candidates;
		if (!allRecords && (query->matchType & ~MATCH_INSENSITIVE_BIT) == kODMatchEqualTo && query->attribute != NULL
			&& CFEqual(odds_standard_attribute(query->attribute), kODAttributeTypeRecordName))
		{
			// Direct lookups instead of enumerating every account
			CFMutableArrayRef named = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
			for (CFIndex i = 0; i < CFArrayGetCount(query->values); i++)
				appendRecord(named, copyNodeRecordNamed(query->node, recordType, CFArrayGetValueAtIndex(query->values, i)));
			candidates = named;
		}
		else
			candidates = isConfigNode(query->node) ? copyConfigRecords(recordType) : copyAllRecords(recordType);

		for (CFIndex i = 0; i < CFArrayGetCount(candidates); i++)
		{
			if (query->maxResults > 0 && CFArrayGetCount(results) >= query->maxResults)
				break;

			ODRecordRef record = (ODRecordRef) CFArrayGetValueAtIndex(candidates, i);
			if (allRecords || recordMatches(query, record))
				CFArrayAppendValue(results, record);
		}
		CFRelease(candidates);
	}

	CFRelease(recordTypes);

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
