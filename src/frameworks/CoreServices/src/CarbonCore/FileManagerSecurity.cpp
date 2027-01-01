/* Copyright (C) 2026 Lubos Dolezel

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

#include <CarbonCore/Files.h>
#include <CarbonCore/MacErrors.h>
#include <CoreFoundation/CFFileSecurity.h>

#if !__LP64__
static CFFileSecurityRef asFileSecurity(FSFileSecurityRef fileSec)
{
	if (!fileSec || CFGetTypeID(fileSec) != CFFileSecurityGetTypeID())
		return nullptr;
	return reinterpret_cast<CFFileSecurityRef>(fileSec);
}

CFTypeID FSFileSecurityGetTypeID(void) { return CFFileSecurityGetTypeID(); }

FSFileSecurityRef FSFileSecurityCreate(CFAllocatorRef alloc)
{
	return reinterpret_cast<FSFileSecurityRef>(CFFileSecurityCreate(alloc));
}

FSFileSecurityRef FSFileSecurityRefCreateCopy(CFAllocatorRef alloc, FSFileSecurityRef fileSec)
{
	CFFileSecurityRef security = asFileSecurity(fileSec);
	return security ? reinterpret_cast<FSFileSecurityRef>(CFFileSecurityCreateCopy(alloc, security)) : nullptr;
}

FSFileSecurityRef FSFileSecurityCreateWithFSPermissionInfo(CFAllocatorRef alloc, const FSPermissionInfo* permissions)
{
	if (!permissions)
		return nullptr;
	FSFileSecurityRef security = permissions->fileSec
		? FSFileSecurityRefCreateCopy(alloc, permissions->fileSec) : FSFileSecurityCreate(alloc);
	if (!security)
		return nullptr;

	if (FSFileSecuritySetOwner(security, permissions->userID) != noErr
		|| FSFileSecuritySetGroup(security, permissions->groupID) != noErr
		|| FSFileSecuritySetMode(security, permissions->mode) != noErr)
	{
		CFRelease(security);
		return nullptr;
	}
	return security;
}

static OSStatus getUUID(FSFileSecurityRef fileSec, CFUUIDBytes* value,
	Boolean (*copy)(CFFileSecurityRef, CFUUIDRef*))
{
	CFFileSecurityRef security = asFileSecurity(fileSec);
	if (!security || !value)
		return paramErr;
	CFUUIDRef uuid;
	if (!copy(security, &uuid))
		return errFSPropertyNotValid;
	*value = CFUUIDGetUUIDBytes(uuid);
	CFRelease(uuid);
	return noErr;
}

static OSStatus setUUID(FSFileSecurityRef fileSec, const CFUUIDBytes* value,
	Boolean (*set)(CFFileSecurityRef, CFUUIDRef))
{
	CFFileSecurityRef security = asFileSecurity(fileSec);
	if (!security || !value)
		return paramErr;
	CFUUIDRef uuid = CFUUIDCreateFromUUIDBytes(CFGetAllocator(security), *value);
	if (!uuid)
		return memFullErr;
	Boolean changed = set(security, uuid);
	CFRelease(uuid);
	return changed ? (OSStatus) noErr : (OSStatus) errFSPropertyNotValid;
}

OSStatus FSFileSecurityGetOwnerUUID(FSFileSecurityRef fileSec, CFUUIDBytes* owner)
{
	return getUUID(fileSec, owner, CFFileSecurityCopyOwnerUUID);
}

OSStatus FSFileSecuritySetOwnerUUID(FSFileSecurityRef fileSec, const CFUUIDBytes* owner)
{
	return setUUID(fileSec, owner, CFFileSecuritySetOwnerUUID);
}

OSStatus FSFileSecurityGetGroupUUID(FSFileSecurityRef fileSec, CFUUIDBytes* group)
{
	return getUUID(fileSec, group, CFFileSecurityCopyGroupUUID);
}

OSStatus FSFileSecuritySetGroupUUID(FSFileSecurityRef fileSec, const CFUUIDBytes* group)
{
	return setUUID(fileSec, group, CFFileSecuritySetGroupUUID);
}

// The lower file-security object does not store ACLs.
OSStatus FSFileSecurityCopyAccessControlList(FSFileSecurityRef fileSec, acl_t* accessControlList)
{
	CFFileSecurityRef security = asFileSecurity(fileSec);
	if (!security || !accessControlList)
		return paramErr;
	*accessControlList = nullptr;
	return CFFileSecurityCopyAccessControlList(security, accessControlList) ? (OSStatus) noErr : (OSStatus) errFSPropertyNotValid;
}

OSStatus FSFileSecuritySetAccessControlList(FSFileSecurityRef fileSec, acl_t accessControlList)
{
	CFFileSecurityRef security = asFileSecurity(fileSec);
	if (!security)
		return paramErr;
	return CFFileSecuritySetAccessControlList(security, accessControlList) ? (OSStatus) noErr : (OSStatus) errFSOperationNotSupported;
}

template <typename Result, typename Property>
static OSStatus getProperty(FSFileSecurityRef fileSec, Result* value, Boolean (*get)(CFFileSecurityRef, Property*))
{
	CFFileSecurityRef security = asFileSecurity(fileSec);
	if (!security || !value)
		return paramErr;
	Property property;
	if (!get(security, &property))
		return errFSPropertyNotValid;
	*value = property;
	return noErr;
}

OSStatus FSFileSecurityGetOwner(FSFileSecurityRef fileSec, UInt32* owner)
{
	return getProperty(fileSec, owner, CFFileSecurityGetOwner);
}

OSStatus FSFileSecuritySetOwner(FSFileSecurityRef fileSec, UInt32 owner)
{
	CFFileSecurityRef security = asFileSecurity(fileSec);
	return security && CFFileSecuritySetOwner(security, owner) ? (OSStatus) noErr : (OSStatus) paramErr;
}

OSStatus FSFileSecurityGetGroup(FSFileSecurityRef fileSec, UInt32* group)
{
	return getProperty(fileSec, group, CFFileSecurityGetGroup);
}

OSStatus FSFileSecuritySetGroup(FSFileSecurityRef fileSec, UInt32 group)
{
	CFFileSecurityRef security = asFileSecurity(fileSec);
	return security && CFFileSecuritySetGroup(security, group) ? (OSStatus) noErr : (OSStatus) paramErr;
}

OSStatus FSFileSecurityGetMode(FSFileSecurityRef fileSec, UInt16* mode)
{
	return getProperty(fileSec, mode, CFFileSecurityGetMode);
}

OSStatus FSFileSecuritySetMode(FSFileSecurityRef fileSec, UInt16 mode)
{
	CFFileSecurityRef security = asFileSecurity(fileSec);
	return security && CFFileSecuritySetMode(security, mode) ? (OSStatus) noErr : (OSStatus) paramErr;
}
#endif
