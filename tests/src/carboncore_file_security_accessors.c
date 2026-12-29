// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

int main(void)
{
	FSFileSecurityRef security = FSFileSecurityCreate(NULL);
	CHECK(security && CFGetTypeID(security) == FSFileSecurityGetTypeID());
	UInt32 owner, group;
	UInt16 mode;
	CHECK(FSFileSecurityGetOwner(security, &owner) != noErr);
	CHECK(FSFileSecuritySetOwner(security, 502) == noErr);
	CHECK(FSFileSecuritySetGroup(security, 61) == noErr);
	CHECK(FSFileSecuritySetMode(security, 0640) == noErr);
	CFUUIDBytes ownerID = {1, 2, 3, 4}, groupID = {4, 3, 2, 1}, actual;
	CHECK(FSFileSecuritySetOwnerUUID(security, &ownerID) == noErr);
	CHECK(FSFileSecuritySetGroupUUID(security, &groupID) == noErr);
	FSFileSecurityRef copy = FSFileSecurityRefCreateCopy(NULL, security);
	CHECK(copy && copy != security);
	CHECK(FSFileSecuritySetOwner(security, 501) == noErr);
	CHECK(FSFileSecurityGetOwner(copy, &owner) == noErr && owner == 502);
	CHECK(FSFileSecurityGetGroup(copy, &group) == noErr && group == 61);
	CHECK(FSFileSecurityGetMode(copy, &mode) == noErr && mode == 0640);
	CHECK(FSFileSecurityGetOwnerUUID(copy, &actual) == noErr && memcmp(&ownerID, &actual, sizeof(actual)) == 0);
	CHECK(FSFileSecurityGetGroupUUID(copy, &actual) == noErr && memcmp(&groupID, &actual, sizeof(actual)) == 0);
	CHECK(FSFileSecurityGetMode(security, NULL) == paramErr);
	FSPermissionInfo permissions = {0};
	permissions.userID = 503;
	permissions.groupID = 62;
	permissions.mode = 0750;
	FSFileSecurityRef fromPermissions = FSFileSecurityCreateWithFSPermissionInfo(NULL, &permissions);
	CHECK(fromPermissions && FSFileSecurityGetMode(fromPermissions, &mode) == noErr && mode == 0750);
	CHECK(FSFileSecurityGetOwner(fromPermissions, &owner) == noErr && owner == 503);
	CHECK(FSFileSecurityGetGroup(fromPermissions, &group) == noErr && group == 62);
	CFRelease(fromPermissions);
	acl_t list = NULL;
	OSStatus result = FSFileSecurityCopyAccessControlList(copy, &list);
	CHECK(result != noErr || list == NULL);
	// A system with ACL storage can accept an empty access control list.
	list = acl_init(0);
	CHECK(list);
	result = FSFileSecuritySetAccessControlList(copy, list);
	CHECK(result == noErr || result == errFSOperationNotSupported);
	acl_free(list);
	CFRelease(copy);
	CFRelease(security);
	return 0;
}
