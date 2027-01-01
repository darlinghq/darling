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

#include <CarbonCore/Folders.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MixedModeCallable.h>
#include <sys/syslimits.h>

OSErr FSDetermineIfRefIsEnclosedByFolder(short domainOrVRefNum, OSType folderType, const FSRef* inRef, Boolean* outResult)
{
	if (!outResult)
		return paramErr;
	*outResult = false;
	if (!inRef)
		return paramErr;
	UInt8 path[PATH_MAX];
	OSStatus result = FSRefMakePath(inRef, path, sizeof(path));
	if (result != noErr)
		return (OSErr) result;
	return DetermineIfPathIsEnclosedByFolder(domainOrVRefNum, folderType, path, false, outResult);
}

#if !__LP64__
FolderManagerNotificationUPP NewFolderManagerNotificationUPP(FolderManagerNotificationProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeFolderManagerNotificationUPP(FolderManagerNotificationUPP userUPP) { (void) userUPP; }

OSStatus InvokeFolderManagerNotificationUPP(OSType message, void* arg, void* userRefCon, FolderManagerNotificationUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(message, arg, userRefCon);
}

OSErr GetFolderName(short vRefNum, OSType foldType, short* foundVRefNum, StrFileName name)
{
	if (!name)
		return paramErr;

	FSRef ref;
	OSStatus result = FSFindFolder(vRefNum, foldType, false, &ref);
	if (result != noErr)
		return (OSErr) result;

	FSSpec spec;
	result = FSGetCatalogInfo(&ref, kFSCatInfoNone, nullptr, nullptr, &spec, nullptr);
	if (result != noErr)
		return (OSErr) result;

	for (unsigned i = 0; i <= spec.name[0]; ++i)
		name[i] = spec.name[i];
	if (foundVRefNum)
		*foundVRefNum = spec.vRefNum;
	return noErr;
}

OSErr FSpDetermineIfSpecIsEnclosedByFolder(short domainOrVRefNum, OSType folderType, const FSSpec* inSpec, Boolean* outResult)
{
	if (!outResult)
		return paramErr;
	*outResult = false;
	if (!inSpec)
		return paramErr;

	FSRef ref;
	OSErr result = FSpMakeFSRef(inSpec, &ref);
	if (result != noErr)
		return result;
	return FSDetermineIfRefIsEnclosedByFolder(domainOrVRefNum, folderType, &ref, outResult);
}
#endif

#include "FileManagerInternal.h"
#include <algorithm>
#include <cstring>
#include <map>
#include <mutex>
#include <tuple>

#if !__LP64__
namespace
{
using RoutingKey = std::pair<OSType, FolderType>;

struct Notification
{
	FolderManagerNotificationUPP proc;
	void* context;
	UInt32 options;
};

std::mutex folderLock;
std::map<FolderType, FolderDesc> descriptors;
std::map<RoutingKey, FolderRouting> routes;
std::vector<Notification> notifications;

bool builtInType(FolderType type)
{
	std::vector<OSType> types;
	appendBuiltInFolderTypes(types);
	return std::find(types.begin(), types.end(), type) != types.end();
}

OSStatus findExtended(short volume, FolderType type, Boolean create, UInt32 flags, const FindFolderUserRedirectionGlobals* user,
	FSRef* result, unsigned depth)
{
	if (!result || depth == 32)
		return paramErr;
	const bool redirect = flags & kFindFolderExtendedFlagsUseOtherUserRecord;
	if (redirect && (!user || user->version != kFolderManagerUserRedirectionGlobalsCurrentVersion))
		return paramErr;

	FolderDesc descriptor;
	bool custom;
	{
		std::lock_guard<std::mutex> guard(folderLock);
		auto found = descriptors.find(type);
		custom = found != descriptors.end();
		if (custom)
			descriptor = found->second;
	}

	OSStatus status;
	if (!custom)
		status = findBuiltInFolder(volume, type, create, result);
	else
	{
		FSRef root;
		const UInt32 noUser = 1u << kFindFolderExtendedFlagsDoNotUseUserFolderBit;
		const bool inUser = !(flags & noUser) && (descriptor.flags & kFolderInLocalOrRemoteUserFolder);
		if (inUser && redirect && user->currentUserFolderDirID)
		{
			std::string path;
			bool remote = (descriptor.flags & kFolderInRemoteUserFolderIfAvailable) && user->remoteUserFolderDirID;
			status = hfsBaseDirectory(remote ? user->remoteUserFolderVRefNum : user->currentUserFolderVRefNum,
				remote ? user->remoteUserFolderDirID : user->currentUserFolderDirID, path);
			if (!status)
				status = folderRefAtPath(path.c_str(), false, &root);
		}
		else if (inUser || descriptor.foldLocation == kCurrentUserFolderLocation)
			status = findBuiltInFolder(kUserDomain, kCurrentUserFolderType, false, &root);
		else if (descriptor.foldLocation == kRootFolder)
		{
			if (volume >= kOnSystemDisk && volume <= kLastDomainConstant)
				status = findBuiltInFolder(volume, kVolumeRootFolderType, false, &root);
			else
				status = FSGetVolumeInfo(volume, 0, nullptr, 0, nullptr, nullptr, &root);
		}
		else if (descriptor.foldLocation == kBlessedFolder)
			status = findBuiltInFolder(volume, kSystemFolderType, false, &root);
		else
			status = findExtended(volume, descriptor.foldLocation, create, flags, user, &root, depth + 1);
		if (status != noErr)
			return status;
		if (descriptor.foldClass == kSpecialFolder || !descriptor.name[0])
			*result = root;
		else
		{
			std::string base;
			if (!FSRefMakePath(&root, base))
				return fnfErr;
			std::string path = fsChildPath(base, hfsNameToUTF8(descriptor.name + 1, descriptor.name[0]));
			status = folderRefAtPath(path.c_str(), create, result);
			if (!status && (flags & (1u << kFindFolderExtendedFlagsDoNotFollowAliasesBit)))
				status = fsRefOfItem((const UInt8*) path.c_str(), result, nullptr);
		}
	}
	return status;
}
}
#endif

OSStatus FSFindFolder(long volume, OSType type, Boolean create, FSRef* location)
{
#if __LP64__
	return findBuiltInFolder(volume, type, create, location);
#else
	return findExtended((short) volume, type, create, 0, nullptr, location, 0);
#endif
}

#if !__LP64__
OSErr FSFindFolderExtended(short vRefNum, OSType folderType, Boolean createFolder, UInt32 flags, void* data, FSRef* foundRef)
{
	return (OSErr) findExtended(vRefNum, folderType, createFolder, flags, static_cast<FindFolderUserRedirectionGlobals*>(data), foundRef, 0);
}

OSErr FindFolderExtended(short vRefNum, OSType folderType, Boolean createFolder, UInt32 flags, void* data,
	short* foundVRefNum, long* foundDirID)
{
	FSRef folder;
	OSErr status = FSFindFolderExtended(vRefNum, folderType, createFolder, flags, data, &folder);
	if (status)
		return status;
	FSCatalogInfo info;
	status = FSGetCatalogInfo(&folder, kFSCatInfoVolume | kFSCatInfoNodeID, &info, nullptr, nullptr, nullptr);
	if (!status)
	{
		if (foundVRefNum)
			*foundVRefNum = info.volume;
		if (foundDirID)
			*foundDirID = info.nodeID;
	}
	return status;
}

// Folders are looked up anew in every call: there is nothing to release or to invalidate
OSErr ReleaseFolder(short vRefNum, OSType folderType)
{
	return noErr;
}

// Folder descriptors of an application's own: Mac OS X 10.14.4 refuses to add one (badFolderDescErr), reads none (paramErr)
// and removes any (noErr) (measured, i386). These follow the documentation of the Mac OS X 10.4 era instead, when programs
// could use them.
OSErr AddFolderDescriptor(FolderType foldType, FolderDescFlags flags, FolderClass foldClass, FolderLocation foldLocation,
	OSType badgeSignature, OSType badgeType, ConstStrFileNameParam name, Boolean replaceFlag)
{
	if (!foldType || !name || name[0] >= sizeof(StrFileName)
		|| (foldClass != kRelativeFolder && foldClass != kRedirectedRelativeFolder && foldClass != kSpecialFolder))
		return badFolderDescErr;
	std::lock_guard<std::mutex> guard(folderLock);
	if (!replaceFlag && (descriptors.count(foldType) || builtInType(foldType)))
		return duplicateFolderDescErr;
	FolderDesc descriptor = {};
	descriptor.descSize = sizeof(descriptor);
	descriptor.foldType = foldType;
	descriptor.flags = flags;
	descriptor.foldClass = foldClass;
	descriptor.foldLocation = foldLocation;
	descriptor.badgeSignature = badgeSignature;
	descriptor.badgeType = badgeType;
	memcpy(descriptor.name, name, 1 + name[0]);
	descriptors[foldType] = descriptor;
	return noErr;
}

OSErr GetFolderDescriptor(FolderType foldType, Size descSize, FolderDesc* foldDesc)
{
	if (!foldDesc || descSize < (Size) sizeof(FolderDesc))
		return badFolderDescErr;
	{
		std::lock_guard<std::mutex> guard(folderLock);
		auto found = descriptors.find(foldType);
		if (found != descriptors.end())
		{
			*foldDesc = found->second;
			return noErr;
		}
	}
	if (!builtInType(foldType))
		return invalidFolderTypeErr;
	// Describe built-in folders with their resolved name and a special-folder class.
	*foldDesc = {};
	foldDesc->descSize = sizeof(*foldDesc);
	foldDesc->foldType = foldType;
	foldDesc->foldClass = kSpecialFolder;
	GetFolderName(kOnAppropriateDisk, foldType, nullptr, foldDesc->name);
	return noErr;
}

OSErr GetFolderTypes(UInt32 requestedTypeCount, UInt32* totalTypeCount, FolderType* theTypes)
{
	if (!totalTypeCount || (requestedTypeCount && !theTypes))
		return paramErr;
	std::vector<OSType> types;
	appendBuiltInFolderTypes(types);
	std::lock_guard<std::mutex> guard(folderLock);
	for (const auto& entry : descriptors)
		types.push_back(entry.first);
	std::sort(types.begin(), types.end());
	types.erase(std::unique(types.begin(), types.end()), types.end());
	*totalTypeCount = types.size();
	if (requestedTypeCount)
		std::copy_n(types.begin(), std::min<size_t>(requestedTypeCount, types.size()), theTypes);
	return noErr;
}

OSErr RemoveFolderDescriptor(FolderType foldType)
{
	std::lock_guard<std::mutex> guard(folderLock);
	if (!descriptors.erase(foldType))
		return invalidFolderTypeErr;
	return noErr;
}

OSErr AddFolderRouting(OSType fileType, FolderType routeFromFolder, FolderType routeToFolder, RoutingFlags flags, Boolean replaceFlag)
{
	std::lock_guard<std::mutex> guard(folderLock);
	RoutingKey key = {fileType, routeFromFolder};
	if (!replaceFlag && routes.count(key))
		return duplicateRoutingErr;
	routes[key] = {sizeof(FolderRouting), fileType, routeFromFolder, routeToFolder, flags};
	return noErr;
}

OSErr RemoveFolderRouting(OSType fileType, FolderType routeFromFolder)
{
	std::lock_guard<std::mutex> guard(folderLock);
	return routes.erase({fileType, routeFromFolder}) ? (OSErr) noErr : (OSErr) routingNotFoundErr;
}

OSErr FindFolderRouting(OSType fileType, FolderType routeFromFolder, FolderType* routeToFolder, RoutingFlags* flags)
{
	if (!routeToFolder)
		return paramErr;
	std::lock_guard<std::mutex> guard(folderLock);
	auto found = routes.find({fileType, routeFromFolder});
	if (found == routes.end())
		return routingNotFoundErr;
	*routeToFolder = found->second.routeToFolder;
	if (flags)
		*flags = found->second.flags;
	return noErr;
}

OSErr GetFolderRoutings(UInt32 requestedRoutingCount, UInt32* totalRoutingCount, Size routingSize, FolderRouting* theRoutings)
{
	if (!totalRoutingCount || (requestedRoutingCount && (!theRoutings || routingSize < (Size) sizeof(FolderRouting))))
		return paramErr;
	std::lock_guard<std::mutex> guard(folderLock);
	*totalRoutingCount = routes.size();
	UInt32 index = 0;
	for (const auto& entry : routes)
	{
		if (index == requestedRoutingCount)
			break;
		memcpy(reinterpret_cast<char*>(theRoutings) + index++ * (size_t) routingSize, &entry.second, sizeof(entry.second));
	}
	return noErr;
}

OSErr InvalidateFolderDescriptorCache(short vRefNum, long dirID)
{
	return noErr;
}

OSErr IdentifyFolder(short vRefNum, long dirID, FolderType* foldType)
{
	if (!foldType)
		return paramErr;
	std::string path;
	OSErr status = hfsBaseDirectory(vRefNum, dirID, path);
	if (status)
		return status;
	FSRef target;
	status = FSPathMakeRef(reinterpret_cast<const UInt8*>(path.c_str()), &target, nullptr);
	if (status)
		return status;

	std::vector<OSType> types;
	appendBuiltInFolderTypes(types);
	{
		std::lock_guard<std::mutex> guard(folderLock);
		for (const auto& entry : descriptors)
			if (!(entry.second.flags & kFolderNeverMatchedInIdentifyFolder))
				types.push_back(entry.first);
	}
	for (OSType type : types)
	{
		FSRef candidate;
		if (!FSFindFolder(vRefNum, type, false, &candidate) && !FSCompareFSRefs(&target, &candidate))
		{
			*foldType = type;
			return noErr;
		}
	}
	return fnfErr;
}

OSErr FolderManagerRegisterNotificationProc(FolderManagerNotificationUPP notificationProc, void* refCon, UInt32 options)
{
	if (!notificationProc)
		return paramErr;
	std::lock_guard<std::mutex> guard(folderLock);
	notifications.push_back({notificationProc, refCon, options});
	return noErr;
}

OSErr FolderManagerUnregisterNotificationProc(FolderManagerNotificationUPP notificationProc, void* refCon)
{
	std::lock_guard<std::mutex> guard(folderLock);
	auto found = std::find_if(notifications.begin(), notifications.end(), [&](const Notification& n) {
		return n.proc == notificationProc && n.context == refCon;
	});
	if (found == notifications.end())
		return fnfErr;
	notifications.erase(found);
	return noErr;
}

OSStatus FolderManagerRegisterCallNotificationProcs(OSType message, void* arg, UInt32 options)
{
	std::vector<Notification> callbacks;
	{
		std::lock_guard<std::mutex> guard(folderLock);
		callbacks = notifications;
	}
	OSStatus firstError = noErr;
	for (const Notification& entry : callbacks)
	{
		OSStatus result = InvokeFolderManagerNotificationUPP(message, arg, entry.context, entry.proc);
		if (result && (options & (1u << kStopIfAnyNotificationProcReturnsErrorBit)))
			return result;
		if (result && !firstError)
			firstError = result;
	}
	return firstError;
}
#endif
