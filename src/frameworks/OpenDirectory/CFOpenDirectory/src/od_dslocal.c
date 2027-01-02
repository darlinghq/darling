/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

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

#include "od_dslocal.h"
#include "od_passwd_file.h"
#include "../include/generated-stubs.h"
#include <CFOpenDirectory/CFOpenDirectoryPriv.h>
#include <CFOpenDirectory/CFOpenDirectoryConstants.h>

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <notify.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#include <uuid/uuid.h>

#define NODE_PATH "/var/db/dslocal/nodes/Default"

// Libinfo doesn't read a larger record, so that must not come into being.
#define MAX_RECORD_SIZE (1024 * 1024)

static const char* const directories[] = { NODE_PATH "/users", NODE_PATH "/groups" };
static const char* const flatFiles[] = { "/etc/passwd", "/etc/group" };

#pragma mark - Names of attributes

#define STANDARD_PREFIX CFSTR("dsAttrTypeStandard:")
#define NATIVE_PREFIX CFSTR("dsAttrTypeNative:")

// The names under which the node stores standard attributes. Those of accounts and groups can be seen with
// `dscl . -read /Users/<service account> dsAttrTypeNative:<name>` on macOS; the others are described in public
// write-ups of the record files. A standard attribute that isn't here is stored under its full name.
static CFStringRef nativeName(CFStringRef attribute)
{
	const struct { CFStringRef standard, native; } names[] = {
		{ kODAttributeTypeRecordName, CFSTR("name") },
		{ kODAttributeTypeUniqueID, CFSTR("uid") },
		{ kODAttributeTypePrimaryGroupID, CFSTR("gid") },
		{ kODAttributeTypeNFSHomeDirectory, CFSTR("home") },
		{ kODAttributeTypeUserShell, CFSTR("shell") },
		{ kODAttributeTypeFullName, CFSTR("realname") },
		{ kODAttributeTypePassword, CFSTR("passwd") },
		{ kODAttributeTypeGUID, CFSTR("generateduid") },
		{ kODAttributeTypeGroupMembership, CFSTR("users") },
		{ kODAttributeTypeGroupMembers, CFSTR("groupmembers") },
		{ kODAttributeTypeNestedGroups, CFSTR("nestedgroups") },
		{ kODAttributeTypeSMBSID, CFSTR("smb_sid") },
		{ kODAttributeTypeComment, CFSTR("comment") },
		{ kODAttributeTypeAuthenticationAuthority, CFSTR("authentication_authority") },
		{ kODAttributeTypeAuthenticationHint, CFSTR("hint") },
		{ kODAttributeTypePicture, CFSTR("picture") },
		{ kODAttributeTypeJPEGPhoto, CFSTR("jpegphoto") },
	};
	bool isNative = CFStringHasPrefix(attribute, NATIVE_PREFIX);

	for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
	{
		if (isNative)
		{
			// The other direction: what is asked for by its native name has a standard one
			if (CFStringGetLength(attribute) == CFStringGetLength(NATIVE_PREFIX) + CFStringGetLength(names[i].native)
				&& CFStringHasSuffix(attribute, names[i].native))
				return names[i].standard;
		}
		else if (CFEqual(attribute, names[i].standard))
			return names[i].native;
	}
	return NULL;
}

CFStringRef odds_standard_attribute(CFStringRef attribute)
{
	CFStringRef standard = CFStringHasPrefix(attribute, NATIVE_PREFIX) ? nativeName(attribute) : NULL;
	return standard != NULL ? standard : attribute;
}

static CFStringRef copyKey(CFStringRef attribute)
{
	if (CFStringHasPrefix(attribute, NATIVE_PREFIX))
	{
		CFIndex prefix = CFStringGetLength(NATIVE_PREFIX);
		return CFStringCreateWithSubstring(NULL, attribute, CFRangeMake(prefix, CFStringGetLength(attribute) - prefix));
	}

	CFStringRef native = nativeName(attribute);
	return CFRetain(native != NULL ? native : attribute);
}

static CFStringRef copyAttribute(CFStringRef key)
{
	if (CFStringHasPrefix(key, STANDARD_PREFIX))
		return CFRetain(key);

	CFStringRef native = CFStringCreateWithFormat(NULL, NULL, CFSTR("%@%@"), NATIVE_PREFIX, key);
	CFStringRef attribute = CFRetain(odds_standard_attribute(native));
	CFRelease(native);
	return attribute;
}

#pragma mark - Helpers

static bool isString(CFTypeRef value)
{
	return value != NULL && CFGetTypeID(value) == CFStringGetTypeID();
}

static bool isValue(CFTypeRef value)
{
	return isString(value) || (value != NULL && CFGetTypeID(value) == CFDataGetTypeID());
}

// Returns a malloc'ed UTF-8 string, NULL also if the text has a NUL
static char* copyText(CFTypeRef value)
{
	if (!isString(value))
		return NULL;

	CFIndex length = CFStringGetLength(value), used = 0;
	CFIndex size = CFStringGetMaximumSizeForEncoding(length, kCFStringEncodingUTF8);
	char* text = malloc(size + 1);

	if (text == NULL)
		return NULL;
	if (CFStringGetBytes(value, CFRangeMake(0, length), kCFStringEncodingUTF8, 0, false, (UInt8*) text, size, &used) != length
		|| memchr(text, '\0', used) != NULL)
	{
		free(text);
		return NULL;
	}
	text[used] = '\0';
	return text;
}

static CFStringRef firstString(CFDictionaryRef attributes, CFStringRef attribute)
{
	CFArrayRef values = CFDictionaryGetValue(attributes, attribute);
	CFTypeRef first = values != NULL && CFArrayGetCount(values) > 0 ? CFArrayGetValueAtIndex(values, 0) : NULL;
	return isString(first) ? first : NULL;
}

static bool sameName(CFStringRef a, CFStringRef b)
{
	return CFStringCompare(a, b, kCFCompareCaseInsensitive) == kCFCompareEqualTo;
}

static bool hasName(CFDictionaryRef attributes, CFStringRef name)
{
	CFArrayRef names = CFDictionaryGetValue(attributes, kODAttributeTypeRecordName);
	CFIndex count = names != NULL ? CFArrayGetCount(names) : 0;

	for (CFIndex i = 0; i < count; i++)
	{
		CFTypeRef other = CFArrayGetValueAtIndex(names, i);
		if (isString(other) && sameName(other, name))
			return true;
	}
	return false;
}

CFIndex odds_error(int err)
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

#pragma mark - Flat files

static void addFlatEntry(const char* name, const char* number, void* context)
{
	CFMutableDictionaryRef entries = context;
	CFStringRef key = CFStringCreateWithCString(NULL, name, kCFStringEncodingUTF8);
	CFStringRef value = CFStringCreateWithCString(NULL, number, kCFStringEncodingUTF8);

	if (key != NULL && value != NULL)
		CFDictionaryAddValue(entries, key, value);
	if (key != NULL)
		CFRelease(key);
	if (value != NULL)
		CFRelease(value);
}

// name -> number, both as written
static CFDictionaryRef copyFlatEntries(enum odds_type type)
{
	CFMutableDictionaryRef entries = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
			&kCFTypeDictionaryValueCallBacks);
	odpw_enumerate(flatFiles[type], addFlatEntry, entries);
	return entries;
}

bool odds_is_flat_account(enum odds_type type, CFStringRef name)
{
	CFDictionaryRef entries = copyFlatEntries(type);
	bool found = CFDictionaryContainsKey(entries, name);
	CFRelease(entries);
	return found;
}

static void addKey(const void* key, const void* value, void* set)
{
	(void) value;
	CFSetAddValue(set, key);
}

CFSetRef odds_copy_flat_names(enum odds_type type)
{
	CFDictionaryRef entries = copyFlatEntries(type);
	CFMutableSetRef names = CFSetCreateMutable(NULL, 0, &kCFTypeSetCallBacks);
	CFDictionaryApplyFunction(entries, addKey, names);
	CFRelease(entries);
	return names;
}

#pragma mark - Reading

static void addStoredAttribute(const void* key, const void* value, void* context)
{
	CFMutableDictionaryRef attributes = context;

	if (!isString(key))
		return;

	CFMutableArrayRef values = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	if (isValue(value))
		CFArrayAppendValue(values, value);
	else if (CFGetTypeID(value) == CFArrayGetTypeID())
	{
		for (CFIndex i = 0; i < CFArrayGetCount(value); i++)
		{
			CFTypeRef item = CFArrayGetValueAtIndex(value, i);
			if (isValue(item))
				CFArrayAppendValue(values, item);
		}
	}

	if (CFArrayGetCount(values) > 0)
	{
		CFStringRef attribute = copyAttribute(key);
		CFDictionarySetValue(attributes, attribute, values);
		CFRelease(attribute);
	}
	CFRelease(values);
}

// The attributes of the record in the file, NULL if it has no record with a name
static CFDictionaryRef copyRecordAtPath(const char* path)
{
	struct stat st;
	CFDictionaryRef attributes = NULL;
	int fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);

	if (fd == -1)
		return NULL;

	if (fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_size <= MAX_RECORD_SIZE)
	{
		CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
		UInt8 buffer[4096];
		ssize_t got;

		while ((got = read(fd, buffer, sizeof(buffer))) > 0 && CFDataGetLength(data) <= MAX_RECORD_SIZE)
			CFDataAppendBytes(data, buffer, got);

		CFPropertyListRef plist = got == 0 ? CFPropertyListCreateWithData(NULL, data, kCFPropertyListImmutable, NULL, NULL) : NULL;
		if (plist != NULL && CFGetTypeID(plist) == CFDictionaryGetTypeID())
		{
			CFMutableDictionaryRef found = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
					&kCFTypeDictionaryValueCallBacks);
			CFDictionaryApplyFunction(plist, addStoredAttribute, found);
			if (firstString(found, kODAttributeTypeRecordName) != NULL)
				attributes = CFRetain(found);
			CFRelease(found);
		}
		if (plist != NULL)
			CFRelease(plist);
		CFRelease(data);
	}

	close(fd);
	return attributes;
}

static int comparePaths(const void* a, const void* b)
{
	return strcmp(*(char* const*) a, *(char* const*) b);
}

// Calls visit for each record, in the order of the file names, until it returns false.
static void visitRecords(enum odds_type type, bool (^visit)(const char* path, CFDictionaryRef attributes))
{
	DIR* dir = opendir(directories[type]);
	char** paths = NULL;
	size_t count = 0;
	struct dirent* entry;
	bool more = true;

	if (dir == NULL)
		return;

	while ((entry = readdir(dir)) != NULL)
	{
		size_t length = strlen(entry->d_name);
		char* path = NULL;
		char** grown;

		if (entry->d_name[0] == '.' || length <= 6 || strcmp(entry->d_name + length - 6, ".plist") != 0)
			continue;
		if (asprintf(&path, "%s/%s", directories[type], entry->d_name) == -1)
			continue;
		grown = realloc(paths, (count + 1) * sizeof(char*));
		if (grown == NULL)
		{
			free(path);
			break;
		}
		paths = grown;
		paths[count++] = path;
	}
	closedir(dir);

	qsort(paths, count, sizeof(char*), comparePaths);
	for (size_t i = 0; i < count; i++)
	{
		CFDictionaryRef attributes = more ? copyRecordAtPath(paths[i]) : NULL;
		if (attributes != NULL)
		{
			more = visit(paths[i], attributes);
			CFRelease(attributes);
		}
		free(paths[i]);
	}
	free(paths);
}

// Returns the record and, if wanted, the malloc'ed path of its file
static CFDictionaryRef copyRecordAndPath(enum odds_type type, CFStringRef name, char** path)
{
	__block CFDictionaryRef found = NULL;
	__block char* foundPath = NULL;
	CFSetRef flat = odds_copy_flat_names(type);

	visitRecords(type, ^bool (const char* candidate, CFDictionaryRef attributes) {
		if (!hasName(attributes, name) || CFSetContainsValue(flat, firstString(attributes, kODAttributeTypeRecordName)))
			return true;
		found = CFRetain(attributes);
		foundPath = strdup(candidate);
		return false;
	});

	CFRelease(flat);
	if (path != NULL)
		*path = foundPath;
	else
		free(foundPath);
	return found;
}

CFDictionaryRef odds_copy_record(enum odds_type type, CFStringRef name)
{
	return copyRecordAndPath(type, name, NULL);
}

CFArrayRef odds_copy_all_records(enum odds_type type)
{
	CFMutableArrayRef records = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	CFSetRef flat = odds_copy_flat_names(type);

	visitRecords(type, ^bool (const char* path, CFDictionaryRef attributes) {
		if (!CFSetContainsValue(flat, firstString(attributes, kODAttributeTypeRecordName)))
			CFArrayAppendValue(records, attributes);
		return true;
	});
	CFRelease(flat);
	return records;
}

#pragma mark - Checks

// A name ends up in the name of a file, in messages and in lists that are separated by these characters.
static bool nameIsValid(CFTypeRef name)
{
	char* text = copyText(name);
	bool valid = text != NULL && text[0] != '\0' && text[0] != '.' && text[0] != '-' && strlen(text) <= 240
		&& strpbrk(text, "/:,\n\r") == NULL;
	free(text);
	return valid;
}

static bool numberIsValid(CFTypeRef number)
{
	char* text = copyText(number);
	bool valid = false;

	if (text != NULL)
	{
		const char* digits = text[0] == '-' ? text + 1 : text;
		size_t length = strlen(digits);

		if (length > 0 && length <= 10 && strspn(digits, "0123456789") == length)
		{
			long long value = atoll(text);
			valid = value >= INT_MIN && value <= UINT_MAX;
		}
	}
	free(text);
	return valid;
}

static long long numberValue(CFStringRef number)
{
	char* text = copyText(number);
	// -2 and 4294967294 are the same account
	long long value = text != NULL ? (long long) (unsigned) atoll(text) : -1;
	free(text);
	return value;
}

static bool uuidIsValid(CFTypeRef uuid)
{
	char* text = copyText(uuid);
	uuid_t parsed;
	bool valid = text != NULL && uuid_parse(text, parsed) == 0;
	free(text);
	return valid;
}

// No password is kept: the record files are readable for everyone, as every process reads them itself. What the
// password attribute may say is that there is none to log in with.
static bool isPasswordMarker(CFTypeRef value)
{
	char* text = copyText(value);
	bool marker = text != NULL && strspn(text, "*") == strlen(text);
	free(text);
	return marker;
}

static bool isSecret(CFStringRef attribute)
{
	return CFEqual(attribute, CFSTR("dsAttrTypeNative:ShadowHashData"))
		|| CFEqual(attribute, CFSTR("dsAttrTypeNative:KerberosKeys"))
		|| CFEqual(attribute, CFSTR("dsAttrTypeNative:HeimdalSRPKey"));
}

static CFIndex checkValues(CFStringRef attribute, CFArrayRef values)
{
	CFIndex count = CFArrayGetCount(values);
	bool isName = CFEqual(attribute, kODAttributeTypeRecordName);
	bool isNumber = CFEqual(attribute, kODAttributeTypeUniqueID) || CFEqual(attribute, kODAttributeTypePrimaryGroupID);
	bool isUUID = CFEqual(attribute, kODAttributeTypeGUID);
	bool isPassword = CFEqual(attribute, kODAttributeTypePassword);
	bool isSingle = isNumber || isUUID || isPassword || CFEqual(attribute, kODAttributeTypeNFSHomeDirectory)
		|| CFEqual(attribute, kODAttributeTypeUserShell);

	if (count > 0 && isSecret(attribute))
		return kODErrorCredentialsMethodNotSupported;
	if ((isSingle && count > 1) || (isName && count == 0))
		return kODErrorRecordAttributeValueSchemaError;

	for (CFIndex i = 0; i < count; i++)
	{
		CFTypeRef value = CFArrayGetValueAtIndex(values, i);

		if (!isValue(value))
			return kODErrorRecordParameterError;
		if (isPassword && !isPasswordMarker(value))
			return kODErrorCredentialsMethodNotSupported;
		if ((isName && !nameIsValid(value)) || (isNumber && !numberIsValid(value)) || (isUUID && !uuidIsValid(value)))
			return kODErrorRecordAttributeValueSchemaError;
		if (isString(value))
		{
			char* text = copyText(value);
			free(text);
			if (text == NULL)
				return kODErrorRecordAttributeValueSchemaError;
		}
	}
	return 0;
}

static CFStringRef numberAttribute(enum odds_type type)
{
	return type == ODDS_USERS ? kODAttributeTypeUniqueID : kODAttributeTypePrimaryGroupID;
}

// Refuses a name or number that another account or record has. ownPath is the file of the record itself; the number is
// only looked at if that is asked for, so that a clash which is there already doesn't block every other change.
static CFIndex checkClashes(enum odds_type type, CFDictionaryRef attributes, const char* ownPath, bool checkNumber)
{
	CFArrayRef names = CFDictionaryGetValue(attributes, kODAttributeTypeRecordName);
	CFStringRef number = checkNumber ? firstString(attributes, numberAttribute(type)) : NULL;
	long long wanted = number != NULL ? numberValue(number) : -1;
	__block bool clash = false;

	CFDictionaryRef flat = copyFlatEntries(type);
	CFIndex count = CFDictionaryGetCount(flat);
	const void** flatNames = calloc(count + 1, sizeof(void*));
	const void** flatNumbers = calloc(count + 1, sizeof(void*));
	if (flatNames != NULL && flatNumbers != NULL)
	{
		CFDictionaryGetKeysAndValues(flat, flatNames, flatNumbers);
		for (CFIndex i = 0; i < count && !clash; i++)
			clash = hasName(attributes, flatNames[i])
				|| (wanted != -1 && numberIsValid(flatNumbers[i]) && numberValue(flatNumbers[i]) == wanted);
	}
	free(flatNames);
	free(flatNumbers);
	CFRelease(flat);

	if (!clash)
	{
		visitRecords(type, ^bool (const char* path, CFDictionaryRef other) {
			if (ownPath != NULL && strcmp(path, ownPath) == 0)
				return true;
			for (CFIndex i = 0; i < CFArrayGetCount(names) && !clash; i++)
				clash = hasName(other, CFArrayGetValueAtIndex(names, i));
			CFStringRef otherNumber = firstString(other, numberAttribute(type));
			if (wanted != -1 && otherNumber != NULL && numberIsValid(otherNumber) && numberValue(otherNumber) == wanted)
				clash = true;
			return !clash;
		});
	}

	return clash ? kODErrorRecordAlreadyExists : 0;
}

#pragma mark - Writing

static bool makeDirectory(const char* path, mode_t mode)
{
	if (mkdir(path, mode) == 0)
		return chmod(path, mode) == 0; // whatever the umask is
	return errno == EEXIST;
}

int odds_lock(void)
{
	static const char* const parents[] = { "/var/db/dslocal", "/var/db/dslocal/nodes", NODE_PATH };

	for (size_t i = 0; i < sizeof(parents) / sizeof(parents[0]); i++)
	{
		if (!makeDirectory(parents[i], 0755))
			return -1;
	}
	if (!makeDirectory(directories[ODDS_USERS], 0755) || !makeDirectory(directories[ODDS_GROUPS], 0755))
		return -1;

	int fd = open(NODE_PATH "/.lock", O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
	if (fd == -1)
		return -1;
	while (flock(fd, LOCK_EX) == -1)
	{
		if (errno != EINTR)
		{
			int err = errno;
			close(fd);
			errno = err;
			return -1;
		}
	}
	return fd;
}

void odds_unlock(int lock)
{
	close(lock);
}

void odds_post_change(enum odds_type type)
{
	// kNotifyDSCacheInvalidationUser and kNotifyDSCacheInvalidationGroup
	notify_post(type == ODDS_USERS ? "com.apple.system.DirectoryService.InvalidateCache.user"
			: "com.apple.system.DirectoryService.InvalidateCache.group");
}

static void addStoredKey(const void* attribute, const void* values, void* plist)
{
	CFStringRef key = copyKey(attribute);
	CFDictionarySetValue(plist, key, values);
	CFRelease(key);
}

// The record appears as a whole or not at all. Everyone may read it, like passwd(5): it has no secrets.
static CFIndex writeRecord(enum odds_type type, CFDictionaryRef attributes, char** path)
{
	CFMutableDictionaryRef plist = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
			&kCFTypeDictionaryValueCallBacks);
	CFDictionaryApplyFunction(attributes, addStoredKey, plist);
	CFDataRef data = CFPropertyListCreateData(NULL, plist, kCFPropertyListXMLFormat_v1_0, 0, NULL);
	CFRelease(plist);

	char* name = copyText(firstString(attributes, kODAttributeTypeRecordName));
	char* finalPath = NULL;
	char* temporary = NULL;
	CFIndex error = 0;
	int fd = -1;

	if (data == NULL || name == NULL || CFDataGetLength(data) > MAX_RECORD_SIZE)
		error = kODErrorRecordAttributeValueSchemaError;
	else if (asprintf(&finalPath, "%s/%s.plist", directories[type], name) == -1
		|| asprintf(&temporary, "%s/.new.XXXXXX", directories[type]) == -1)
		error = kODErrorPluginError;
	else if ((fd = mkstemp(temporary)) == -1)
		error = odds_error(errno);
	else
	{
		const UInt8* bytes = CFDataGetBytePtr(data);
		size_t left = CFDataGetLength(data);
		bool ok = fchmod(fd, 0644) == 0;

		while (ok && left > 0)
		{
			ssize_t written = write(fd, bytes, left);
			if (written == -1 && errno == EINTR)
				continue;
			ok = written > 0;
			if (ok)
			{
				bytes += written;
				left -= written;
			}
		}
		ok = ok && fsync(fd) == 0;
		int err = errno;
		if (close(fd) != 0 && ok)
		{
			ok = false;
			err = errno;
		}
		if (ok && rename(temporary, finalPath) != 0)
		{
			ok = false;
			err = errno;
		}
		if (!ok)
		{
			unlink(temporary);
			error = odds_error(err);
		}
	}

	if (data != NULL)
		CFRelease(data);
	free(name);
	free(temporary);
	if (error == 0 && path != NULL)
		*path = finalPath;
	else
		free(finalPath);
	return error;
}

CFIndex odds_create(enum odds_type type, CFDictionaryRef attributes)
{
	CFIndex count = CFDictionaryGetCount(attributes);
	const void* names[count + 1];
	const void* values[count + 1];
	CFIndex error = 0;

	if (geteuid() != 0)
		return kODErrorRecordPermissionError;

	CFDictionaryGetKeysAndValues(attributes, names, values);
	for (CFIndex i = 0; i < count && error == 0; i++)
		error = checkValues(names[i], values[i]);
	if (error != 0)
		return error;

	int lock = odds_lock();
	if (lock == -1)
		return odds_error(errno);

	error = checkClashes(type, attributes, NULL, true);
	if (error == 0)
		error = writeRecord(type, attributes, NULL);
	odds_unlock(lock);

	if (error == 0)
		odds_post_change(type);
	return error;
}

static CFIndex indexOfValue(CFArrayRef values, CFTypeRef value)
{
	return CFArrayGetFirstIndexOfValue(values, CFRangeMake(0, CFArrayGetCount(values)), value);
}

CFArrayRef odds_copy_edited_values(CFArrayRef current, const struct odds_edit* edit, CFIndex* error)
{
	CFIndex count = CFArrayGetCount(edit->values);
	CFMutableArrayRef values;

	*error = 0;
	if (edit->operation == ODDS_SET)
		return CFRetain(edit->values);

	values = current != NULL ? CFArrayCreateMutableCopy(NULL, 0, current) : CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	for (CFIndex i = 0; i < count; i++)
	{
		CFTypeRef value = CFArrayGetValueAtIndex(edit->values, i);
		CFIndex index = indexOfValue(values, value);

		if (edit->operation == ODDS_REMOVE)
		{
			if (index == kCFNotFound)
			{
				*error = kODErrorRecordAttributeValueNotFound;
				CFRelease(values);
				return NULL;
			}
			CFArrayRemoveValueAtIndex(values, index);
		}
		else if (index == kCFNotFound || !CFEqual(edit->attribute, kODAttributeTypeRecordName))
			CFArrayAppendValue(values, value); // a name is either there or not, other values can be repeated
	}
	return values;
}

CFIndex odds_update(enum odds_type type, CFStringRef name, const struct odds_edit* edits, CFIndex count,
		CFDictionaryRef* result)
{
	char* path = NULL;
	char* newPath = NULL;
	CFIndex error = 0;
	bool namesChange = false, numberChanges = false;

	*result = NULL;
	if (geteuid() != 0)
		return kODErrorRecordPermissionError;

	int lock = odds_lock();
	if (lock == -1)
		return odds_error(errno);

	CFDictionaryRef current = copyRecordAndPath(type, name, &path);
	if (current == NULL)
	{
		odds_unlock(lock);
		return kODErrorRecordNoLongerExists;
	}
	CFMutableDictionaryRef changed = CFDictionaryCreateMutableCopy(NULL, 0, current);

	for (CFIndex i = 0; i < count && error == 0; i++)
	{
		CFStringRef attribute = edits[i].attribute;
		CFArrayRef old = CFDictionaryGetValue(changed, attribute);
		CFArrayRef values = odds_copy_edited_values(old, &edits[i], &error);

		if (values == NULL)
			break;

		if (CFEqual(attribute, kODAttributeTypeRecordName))
		{
			namesChange = true;
			if (CFArrayGetCount(values) == 0 && edits[i].operation == ODDS_SET)
			{
				// A record can't be without a name; what goes are the aliases.
				CFTypeRef first = firstString(changed, attribute);
				CFRelease(values);
				values = CFArrayCreate(NULL, &first, 1, &kCFTypeArrayCallBacks);
			}
		}
		if (CFEqual(attribute, numberAttribute(type)))
			numberChanges = true;

		error = checkValues(attribute, values);
		if (error == 0)
		{
			if (CFArrayGetCount(values) == 0)
				CFDictionaryRemoveValue(changed, attribute);
			else
				CFDictionarySetValue(changed, attribute, values);
		}
		CFRelease(values);
	}

	if (error == 0 && (namesChange || numberChanges))
		error = checkClashes(type, changed, path, numberChanges);
	if (error == 0 && !CFEqual(current, changed))
	{
		error = writeRecord(type, changed, &newPath);
		if (error == 0 && path != NULL && strcmp(path, newPath) != 0)
			unlink(path); // the record has a new name
	}
	odds_unlock(lock);

	if (error == 0)
	{
		*result = CFRetain(changed);
		odds_post_change(type);
	}
	CFRelease(changed);
	CFRelease(current);
	free(path);
	free(newPath);
	return error;
}

CFIndex odds_delete(enum odds_type type, CFStringRef name)
{
	char* path = NULL;
	CFIndex error = 0;

	if (geteuid() != 0)
		return kODErrorRecordPermissionError;

	int lock = odds_lock();
	if (lock == -1)
		return odds_error(errno);

	CFDictionaryRef record = copyRecordAndPath(type, name, &path);
	if (record == NULL || path == NULL)
		error = kODErrorRecordNoLongerExists;
	else if (unlink(path) != 0)
		error = odds_error(errno);
	odds_unlock(lock);

	if (record != NULL)
		CFRelease(record);
	free(path);
	if (error == 0)
		odds_post_change(type);
	return error;
}
