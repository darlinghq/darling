// Copyright (C) 2027 Lubos Dolezel
//
// Creating, changing and deleting records of the local node through the OpenDirectory C API:
// - a caller that isn't root gets kODErrorRecordPermissionError, the search node is read-only
//   (kODErrorRecordReadOnlyNode), a type that the node doesn't have is kODErrorRecordInvalidType;
// - a new record has a UUID, is an account for getpwnam() at once, and its name, aliases and number can't be taken by
//   another record (kODErrorRecordAlreadyExists);
// - ODRecordSetValue(), ODRecordAddValue() and ODRecordRemoveValue() are stored when they return;
// - members are kept by name and by UUID, a nested group by UUID;
// - a change of a deleted record is kODErrorRecordNoLongerExists; the node stores no passwords
//   (kODErrorCredentialsMethodNotSupported).
#include "local_directory_test.h"
#include <CoreFoundation/CoreFoundation.h>
#include <OpenDirectory/OpenDirectory.h>
#include <grp.h>
#include <pwd.h>

static int error_is(CFErrorRef* error, CFIndex code)
{
	int ok = code == 0 ? *error == NULL
		: *error != NULL && CFErrorGetCode(*error) == code
			&& CFEqual(CFErrorGetDomain(*error), CFSTR("com.apple.OpenDirectory"));
	if (!ok)
		printf("  (got error %ld)\n", *error != NULL ? (long) CFErrorGetCode(*error) : 0L);
	if (*error != NULL)
		CFRelease(*error);
	*error = NULL;
	return ok;
}

static CFStringRef str(const char* prefix)
{
	return CFStringCreateWithFormat(NULL, NULL, CFSTR("%s%s"), prefix, ARCH_NAME);
}

static int count_of(ODRecordRef record, CFStringRef attribute)
{
	CFArrayRef values = ODRecordCopyValues(record, attribute, NULL);
	int count = values != NULL ? (int) CFArrayGetCount(values) : 0;
	if (values != NULL)
		CFRelease(values);
	return count;
}

static int has_value(ODRecordRef record, CFStringRef attribute, CFTypeRef value)
{
	CFArrayRef values = ODRecordCopyValues(record, attribute, NULL);
	int found = values != NULL && CFArrayContainsValue(values, CFRangeMake(0, CFArrayGetCount(values)), value);
	if (values != NULL)
		CFRelease(values);
	return found;
}

static ODRecordRef create(ODNodeRef node, CFStringRef type, CFStringRef name, CFStringRef numberAttribute, int number,
		CFErrorRef* error)
{
	CFStringRef text = CFStringCreateWithFormat(NULL, NULL, CFSTR("%d"), number);
	const void* keys[] = { numberAttribute, kODAttributeTypePrimaryGroupID };
	const void* values[] = { text, text };
	CFIndex count = CFEqual(numberAttribute, kODAttributeTypePrimaryGroupID) ? 1 : 2;
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, keys, values, count, &kCFTypeDictionaryKeyCallBacks,
			&kCFTypeDictionaryValueCallBacks);
	ODRecordRef record = ODNodeCreateRecord(node, type, name, attributes, error);
	CFRelease(attributes);
	CFRelease(text);
	return record;
}

static int query_count(ODNodeRef node, CFStringRef type, CFStringRef attribute, CFStringRef value, CFStringRef expected)
{
	ODQueryRef query = ODQueryCreateWithNode(NULL, node, type, attribute, kODMatchEqualTo, value, NULL, 0, NULL);
	CFArrayRef results = query != NULL ? ODQueryCopyResults(query, false, NULL) : NULL;
	int count = 0;
	for (CFIndex i = 0; results != NULL && i < CFArrayGetCount(results); i++)
		count += CFEqual(ODRecordGetRecordName((ODRecordRef) CFArrayGetValueAtIndex(results, i)), expected);
	if (results != NULL)
		CFRelease(results);
	if (query != NULL)
		CFRelease(query);
	return count;
}

int main(int argc, char** argv)
{
	signal(SIGALRM, on_alarm);
	alarm(120);

	int id = ARCH_ID(450);
	CFErrorRef error = NULL;
	ODNodeRef node = ODNodeCreateWithName(NULL, kODSessionDefault, CFSTR("/Local/Default"), &error);
	ODNodeRef search = ODNodeCreateWithNodeType(NULL, kODSessionDefault, kODNodeTypeAuthentication, NULL);
	CFStringRef name = str("_odtest"), alias = str("odtest"), other = str("_odtest_b"), groupName = str("_odtest_g");
	char cname[64], calias[64];
	snprintf(cname, sizeof(cname), "_odtest%s", ARCH_NAME);
	snprintf(calias, sizeof(calias), "odtest%s", ARCH_NAME);
	CHECK(node != NULL && search != NULL);
	if (node == NULL || search == NULL)
		return 1;

	if (argc < 2)
	{
		if (geteuid() != 0)
		{
			CHECK(create(node, kODRecordTypeUsers, name, kODAttributeTypeUniqueID, id, &error) == NULL);
			CHECK(error_is(&error, kODErrorRecordPermissionError));
			CHECK(getpwnam(cname) == NULL);
		}
		if (g_failures)
			return finish();
		return restart_as_root();
	}

	// Creating
	CHECK(create(search, kODRecordTypeUsers, name, kODAttributeTypeUniqueID, id, &error) == NULL);
	CHECK(error_is(&error, kODErrorRecordReadOnlyNode));
	CHECK(ODNodeCreateRecord(node, kODRecordTypePrinters, name, NULL, &error) == NULL);
	CHECK(error_is(&error, kODErrorRecordInvalidType));
	CHECK(ODNodeCreateRecord(node, kODRecordTypeUsers, NULL, NULL, &error) == NULL);
	CHECK(error_is(&error, kODErrorRecordParameterError));
	CHECK(ODNodeCreateRecord(node, kODRecordTypeUsers, CFSTR("../odtest"), NULL, &error) == NULL);
	CHECK(error != NULL);
	if (error != NULL)
		CFRelease(error);
	error = NULL;

	ODRecordRef user = create(node, kODRecordTypeUsers, name, kODAttributeTypeUniqueID, id, &error);
	CHECK(user != NULL && error_is(&error, 0));
	ODRecordRef group = create(node, kODRecordTypeGroups, groupName, kODAttributeTypePrimaryGroupID, id, &error);
	CHECK(group != NULL && error_is(&error, 0));
	if (user == NULL || group == NULL)
		return finish();
	CHECK(CFEqual(ODRecordGetRecordName(user), name));
	CHECK(count_of(user, kODAttributeTypeGUID) == 1);
	struct passwd* pw = getpwnam(cname);
	CHECK(pw != NULL && pw->pw_uid == (uid_t) id && pw->pw_gid == (gid_t) id);

	// What is taken
	CHECK(ODNodeCreateRecord(node, kODRecordTypeUsers, name, NULL, &error) == NULL);
	CHECK(error_is(&error, kODErrorRecordAlreadyExists));
	CHECK(ODNodeCreateRecord(node, kODRecordTypeUsers, CFSTR("root"), NULL, &error) == NULL);
	CHECK(error_is(&error, kODErrorRecordAlreadyExists));
	CHECK(create(node, kODRecordTypeUsers, other, kODAttributeTypeUniqueID, id, &error) == NULL);
	CHECK(error_is(&error, kODErrorRecordAlreadyExists));
	CHECK(create(node, kODRecordTypeUsers, other, kODAttributeTypeUniqueID, 0, &error) == NULL);
	CHECK(error_is(&error, kODErrorRecordAlreadyExists));

	// Changing
	CHECK(ODRecordSetValue(user, kODAttributeTypeUserShell, CFSTR("/usr/bin/false"), &error) && error_is(&error, 0));
	CHECK(ODRecordSetValue(user, kODAttributeTypeFullName, CFSTR("Name: <a & b>, c"), &error) && error_is(&error, 0));
	CHECK(ODRecordSetValue(user, CFSTR("dsAttrTypeNative:odtest"), CFSTR("own"), &error) && error_is(&error, 0));
	CHECK(ODRecordAddValue(user, kODAttributeTypeRecordName, alias, &error) && error_is(&error, 0));
	pw = getpwnam(calias);
	CHECK(pw != NULL && strcmp(pw->pw_name, cname) == 0 && strcmp(pw->pw_shell, "/usr/bin/false") == 0);
	CHECK(ODRecordAddValue(user, kODAttributeTypeKeywords, CFSTR("one"), &error) && error_is(&error, 0));
	CHECK(ODRecordAddValue(user, kODAttributeTypeKeywords, CFSTR("two"), &error) && error_is(&error, 0));
	CHECK(ODRecordRemoveValue(user, kODAttributeTypeKeywords, CFSTR("one"), &error) && error_is(&error, 0));
	CHECK(!ODRecordRemoveValue(user, kODAttributeTypeKeywords, CFSTR("three"), &error));
	CHECK(error_is(&error, kODErrorRecordAttributeValueNotFound));
	CHECK(!ODRecordSetValue(user, kODAttributeTypeUniqueID, CFSTR("0"), &error));
	CHECK(error_is(&error, kODErrorRecordAlreadyExists));

	ODRecordRef again = ODNodeCopyRecord(search, kODRecordTypeUsers, alias, NULL, &error);
	CHECK(again != NULL && error_is(&error, 0));
	if (again != NULL)
	{
		CHECK(CFEqual(ODRecordGetRecordName(again), name));
		CHECK(has_value(again, kODAttributeTypeFullName, CFSTR("Name: <a & b>, c")));
		CHECK(has_value(again, CFSTR("dsAttrTypeNative:odtest"), CFSTR("own")));
		CHECK(has_value(again, CFSTR("dsAttrTypeNative:shell"), CFSTR("/usr/bin/false")));
		CHECK(count_of(again, kODAttributeTypeKeywords) == 1 && has_value(again, kODAttributeTypeKeywords, CFSTR("two")));
		CHECK(count_of(again, kODAttributeTypeRecordName) == 2);

		// ODRecordSynchronize() gets what another copy of the record has stored.
		CHECK(ODRecordSetValue(again, kODAttributeTypeComment, CFSTR("later"), &error) && error_is(&error, 0));
		CHECK(count_of(user, kODAttributeTypeComment) == 0);
		CHECK(ODRecordSynchronize(user, &error) && error_is(&error, 0));
		CHECK(has_value(user, kODAttributeTypeComment, CFSTR("later")));
		CFRelease(again);
	}

	// An attribute without values is removed, and removing an absent one is no error.
	CFArrayRef none = CFArrayCreate(NULL, NULL, 0, &kCFTypeArrayCallBacks);
	CHECK(ODRecordSetValue(user, kODAttributeTypeComment, none, &error) && error_is(&error, 0));
	CHECK(count_of(user, kODAttributeTypeComment) == 0);
	CHECK(ODRecordSetValue(user, kODAttributeTypeAuthenticationAuthority, none, &error) && error_is(&error, 0));
	CFRelease(none);

	CFStringRef number = CFStringCreateWithFormat(NULL, NULL, CFSTR("%d"), id);
	CHECK(query_count(search, kODRecordTypeUsers, kODAttributeTypeUniqueID, number, name) == 1);
	CHECK(query_count(node, kODRecordTypeUsers, kODAttributeTypeRecordName, alias, name) == 1);
	CHECK(query_count(node, kODRecordTypeUsers, kODAttributeTypeAllAttributes, NULL, name) <= 1);
	CFRelease(number);

	// A standard type without records is no error
	ODQueryRef query = ODQueryCreateWithNode(NULL, node, kODRecordTypePrinters, kODAttributeTypeRecordName, kODMatchAny, NULL,
			NULL, 0, NULL);
	CFArrayRef printers = ODQueryCopyResults(query, false, &error);
	CHECK(printers != NULL && CFArrayGetCount(printers) == 0 && error_is(&error, 0));
	if (printers != NULL)
		CFRelease(printers);
	CFRelease(query);

	// A session with another computer isn't one with this one
	const void* key = kODSessionProxyAddress;
	const void* address = CFSTR("192.0.2.1");
	CFDictionaryRef options = CFDictionaryCreate(NULL, &key, &address, 1, &kCFTypeDictionaryKeyCallBacks,
			&kCFTypeDictionaryValueCallBacks);
	CHECK(ODSessionCreate(NULL, options, &error) == NULL && error != NULL);
	if (error != NULL)
		CFRelease(error);
	error = NULL;
	CFRelease(options);

	// Members
	CFArrayRef uuids = ODRecordCopyValues(user, kODAttributeTypeGUID, NULL);
	CFTypeRef uuid = uuids != NULL ? CFArrayGetValueAtIndex(uuids, 0) : CFSTR("");
	CHECK(!ODRecordContainsMember(group, user, &error) || id == (int) getpwnam(cname)->pw_gid);
	CHECK(error_is(&error, 0));
	CHECK(ODRecordAddMember(group, user, &error) && error_is(&error, 0));
	CHECK(ODRecordAddMember(group, user, &error) && error_is(&error, 0));
	CHECK(count_of(group, kODAttributeTypeGroupMembership) == 1 && has_value(group, kODAttributeTypeGroupMembership, name));
	CHECK(count_of(group, kODAttributeTypeGroupMembers) == 1 && has_value(group, kODAttributeTypeGroupMembers, uuid));
	CHECK(ODRecordContainsMember(group, user, &error) && error_is(&error, 0));
	ODRecordRef outer = create(node, kODRecordTypeGroups, other, kODAttributeTypePrimaryGroupID, id + 1, &error);
	CHECK(outer != NULL && error_is(&error, 0));
	if (outer != NULL)
	{
		CHECK(!ODRecordContainsMember(outer, user, &error) && error_is(&error, 0));
		CHECK(ODRecordAddMember(outer, group, &error) && error_is(&error, 0));
		CHECK(count_of(outer, kODAttributeTypeNestedGroups) == 1);
		CHECK(ODRecordContainsMember(outer, group, &error) && error_is(&error, 0));
		CHECK(ODRecordContainsMember(outer, user, &error) && error_is(&error, 0));
		CHECK(ODRecordDelete(outer, &error) && error_is(&error, 0));
		CHECK(!ODRecordSetValue(outer, kODAttributeTypeComment, CFSTR("x"), &error));
		CHECK(error_is(&error, kODErrorRecordNoLongerExists));
		CFRelease(outer);
	}
	CHECK(!ODRecordAddMember(user, group, &error));
	CHECK(error_is(&error, kODErrorRecordInvalidType));
	CHECK(ODRecordRemoveMember(group, user, &error) && error_is(&error, 0));
	CHECK(count_of(group, kODAttributeTypeGroupMembership) == 0 && count_of(group, kODAttributeTypeGroupMembers) == 0);
	if (uuids != NULL)
		CFRelease(uuids);

	// No passwords
	CHECK(!ODRecordChangePassword(user, NULL, CFSTR("secret"), &error));
	CHECK(error_is(&error, kODErrorCredentialsMethodNotSupported));
	CHECK(!ODRecordVerifyPassword(user, CFSTR("secret"), &error) && error != NULL);
	if (error != NULL)
		CFRelease(error);
	error = NULL;

	// The system's accounts stay
	ODRecordRef root = ODNodeCopyRecord(node, kODRecordTypeUsers, CFSTR("root"), NULL, &error);
	CHECK(root != NULL && error_is(&error, 0));
	CHECK(!ODRecordDelete(root, &error) && error_is(&error, kODErrorRecordPermissionError));
	CFRelease(root);

	CHECK(ODRecordDelete(group, &error) && error_is(&error, 0));
	CHECK(ODRecordDelete(user, &error) && error_is(&error, 0));
	CHECK(!ODRecordDelete(user, &error) && error_is(&error, kODErrorRecordNoLongerExists));
	CHECK(!ODRecordSynchronize(user, &error) && error_is(&error, kODErrorRecordNoLongerExists));
	CHECK(getpwnam(cname) == NULL && getpwnam(calias) == NULL);
	CFRelease(group);
	CFRelease(user);
	CFRelease(search);
	CFRelease(node);

	return finish();
}
