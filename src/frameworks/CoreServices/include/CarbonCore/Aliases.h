/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#ifndef _CC_ALIASES_H
#define _CC_ALIASES_H

#include <CarbonCore/Files.h>
#include <CoreFoundation/CFString.h>

#ifdef __cplusplus
extern "C" {
#endif

// Resolve alias files; the result is the item the alias names, or the file itself when it is not an alias file.
enum {
	kResolveAliasFileNoUI = 0x00000001,
	kResolveAliasTryFileIDFirst = 0x00000002
};

OSErr FSResolveAliasFile(FSRef *theRef, Boolean resolveAliasChains, Boolean *targetIsFolder, Boolean *wasAliased);
OSErr FSResolveAliasFileWithMountFlags(FSRef *theRef, Boolean resolveAliasChains, Boolean *targetIsFolder, Boolean *wasAliased, unsigned long mountFlags);
OSErr FSIsAliasFile(const FSRef *fileRef, Boolean *aliasFileFlag, Boolean *folderFlag);

// The Alias Manager's record, as seen by applications: a handle whose first bytes are the user type
// (4 bytes) and the size of the record in bytes (big-endian, 2 bytes); the rest is private.
struct AliasRecord {
	UInt8 hidden[6];
};
typedef struct AliasRecord AliasRecord;
typedef AliasRecord *AliasPtr;
typedef AliasPtr *AliasHandle;

typedef UInt32 FSAliasInfoBitmap;
enum {
	kFSAliasInfoNone = 0x00000000,
	kFSAliasInfoVolumeCreateDate = 0x00000001,
	kFSAliasInfoTargetCreateDate = 0x00000002,
	kFSAliasInfoFinderInfo = 0x00000004,
	kFSAliasInfoIsDirectory = 0x00000008,
	kFSAliasInfoIDs = 0x00000010,
	kFSAliasInfoFSInfo = 0x00000020,
	kFSAliasInfoVolumeFlags = 0x00000040
};

#pragma pack(push, 2)
struct FSAliasInfo {
	UTCDateTime volumeCreateDate;
	UTCDateTime targetCreateDate;
	OSType fileType;
	OSType fileCreator;
	UInt32 parentDirID;
	UInt32 nodeID;
	UInt16 filesystemID;
	UInt16 signature;
	Boolean volumeIsBootVolume;
	Boolean volumeIsAutomounted;
	Boolean volumeIsEjectable;
	Boolean volumeHasPersistentFileIDs;
	Boolean isDirectory;
};
#pragma pack(pop)
typedef struct FSAliasInfo FSAliasInfo;
typedef FSAliasInfo *FSAliasInfoPtr;

OSErr FSNewAlias(const FSRef *fromFile, const FSRef *target, AliasHandle *inAlias);
OSErr FSNewAliasMinimal(const FSRef *target, AliasHandle *inAlias);
OSErr FSNewAliasUnicode(const FSRef* fromFile, const FSRef* targetParentRef, UniCharCount targetNameLength,
	const UniChar* targetName, AliasHandle* inAlias, Boolean* isDirectory);
OSErr FSNewAliasMinimalUnicode(const FSRef* targetParentRef, UniCharCount targetNameLength, const UniChar* targetName,
	AliasHandle* inAlias, Boolean* isDirectory);
OSStatus FSCopyAliasInfo(AliasHandle inAlias, HFSUniStr255 *targetName, HFSUniStr255 *volumeName,
	CFStringRef *pathString, FSAliasInfoBitmap *whichInfo, FSAliasInfo *info);
Size GetAliasSize(AliasHandle alias);
Size GetAliasSizeFromPtr(const AliasRecord* alias);
OSType GetAliasUserType(AliasHandle alias);
void SetAliasUserType(AliasHandle alias, OSType userType);
OSType GetAliasUserTypeFromPtr(const AliasRecord* alias);
void SetAliasUserTypeWithPtr(AliasPtr alias, OSType userType);
OSErr FSResolveAlias(const FSRef* fromFile, AliasHandle alias, FSRef* target, Boolean* wasChanged);
OSErr FSResolveAliasWithMountFlags(const FSRef* fromFile, AliasHandle inAlias, FSRef* target, Boolean* wasChanged, unsigned long mountFlags);
OSErr FSFollowFinderAlias(FSRef* fromFile, AliasHandle alias, Boolean logon, FSRef* target, Boolean* wasChanged);
OSErr FSUpdateAlias(const FSRef* fromFile, const FSRef* target, AliasHandle alias, Boolean* wasChanged);

// Rules of the matching calls
enum {
	kARMMountVol = 0x00000001,
	kARMNoUI = 0x00000002,
	kARMMultVols = 0x00000008,
	kARMSearch = 0x00000100,
	kARMSearchMore = 0x00000200,
	kARMSearchRelFirst = 0x00000400,
	kARMTryFileIDFirst = 0x00000800
};

// Returning true discards the candidate; quitFlag ends the search.
typedef Boolean (*FSAliasFilterProcPtr)(const FSRef* ref, Boolean* quitFlag, Ptr myDataPtr);

// At most one match, where FSResolveAlias finds it. kARMSearch or kARMSearchMore is required.
OSStatus FSMatchAliasBulk(const FSRef* fromFile, unsigned long rulesMask, AliasHandle inAlias, short* aliasCount,
	FSRef* aliasList, Boolean* needsUpdate, FSAliasFilterProcPtr aliasFilter, void* yourDataPtr);


#ifndef __LP64__
OSErr UpdateAlias(const FSSpec* fromFile, const FSSpec* target, AliasHandle alias, Boolean* wasChanged);
OSErr NewAlias( const FSSpec* fromFile, const FSSpec* target, AliasHandle* result);
OSErr NewAliasMinimal(const FSSpec* target, AliasHandle* alias);
OSErr NewAliasMinimalFromFullPath(short fullPathLength, const void* fullPath, ConstStr32Param zoneName, ConstStr31Param serverName, AliasHandle* alias);
OSErr ResolveAlias(const FSSpec* fromFile, AliasHandle alias, FSSpec* target, Boolean* wasChanged);
OSErr ResolveAliasWithMountFlags(const FSSpec* fromFile, AliasHandle alias, FSSpec* target, Boolean* wasChanged, unsigned long mountFlags);
OSErr ResolveAliasFile(FSSpec *theSpec, Boolean resolveAliasChains, Boolean *targetIsFolder, Boolean *wasAliased);
// Resolves the alias of a Finder alias file (fromFile is that file) without updating the alias record; logon is not used
OSErr FollowFinderAlias(const FSSpec* fromFile, AliasHandle alias, Boolean logon, FSSpec* target, Boolean* wasChanged);
OSErr ResolveAliasFileWithMountFlags(FSSpec *theSpec, Boolean resolveAliasChains, Boolean *targetIsFolder, Boolean *wasAliased, unsigned long mountFlags);
OSErr ResolveAliasFileWithMountFlagsNoUI(FSSpec* theSpec, Boolean resolveAliasChains, Boolean* targetIsFolder,
	Boolean* wasAliased, unsigned long mountFlags);
OSErr IsAliasFile(const FSSpec *fileFSSpec, Boolean *aliasFileFlag, Boolean *folderFlag);

typedef short AliasInfoType;
enum {
	asiZoneName = -3,
	asiServerName = -2,
	asiVolumeName = -1,
	asiAliasName = 0,
	asiParentName = 1
};
typedef FSSpec* FSSpecArrayPtr;
typedef Boolean (*AliasFilterProcPtr)(CInfoPBPtr cpbPtr, Boolean* quitFlag, Ptr myDataPtr);
typedef AliasFilterProcPtr AliasFilterUPP;
AliasFilterUPP NewAliasFilterUPP(AliasFilterProcPtr userRoutine);
void DisposeAliasFilterUPP(AliasFilterUPP userUPP);
Boolean InvokeAliasFilterUPP(CInfoPBPtr cpbPtr, Boolean* quitFlag, Ptr myDataPtr, AliasFilterUPP userUPP);
OSErr FSMatchAlias(const FSRef* fromFile, unsigned long rulesMask, AliasHandle inAlias, short* aliasCount,
	FSRef* aliasList, Boolean* needsUpdate, AliasFilterUPP aliasFilter, void* yourDataPtr);
OSErr FSMatchAliasNoUI(const FSRef* fromFile, unsigned long rulesMask, AliasHandle inAlias, short* aliasCount,
	FSRef* aliasList, Boolean* needsUpdate, AliasFilterUPP aliasFilter, void* yourDataPtr);
OSErr MatchAlias(const FSSpec* fromFile, unsigned long rulesMask, AliasHandle alias, short* aliasCount,
	FSSpecArrayPtr aliasList, Boolean* needsUpdate, AliasFilterUPP aliasFilter, void* yourDataPtr);
OSErr MatchAliasNoUI(const FSSpec* fromFile, unsigned long rulesMask, AliasHandle alias, short* aliasCount,
	FSSpecArrayPtr aliasList, Boolean* needsUpdate, AliasFilterUPP aliasFilter, void* yourDataPtr);
OSErr GetAliasInfo(const AliasHandle alias, AliasInfoType index, Str63 theString);
#endif

#ifdef __cplusplus
}
#endif

#endif
