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


#ifndef _CS_FOLDERS_H
#define _CS_FOLDERS_H
#include <CoreServices/MacTypes.h>
#include <CarbonCore/Files.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The folder types of FindFolder and FSFindFolder (declared here, not in Files.h). */
enum
{
	kSystemFolderType = 'macs',
	kDesktopFolderType = 'desk',
	kSystemDesktopFolderType = 'sdsk',
	kTrashFolderType = 'trsh',
	kSystemTrashFolderType = 'strs',
	kWhereToEmptyTrashFolderType = 'empt',
	kPrintMonitorDocsFolderType = 'prnt',
	kStartupFolderType = 'strt',
	kShutdownFolderType = 'shdf',
	kAppleMenuFolderType = 'amnu',
	kControlPanelFolderType = 'ctrl',
	kSystemControlPanelFolderType = 'sctl',
	kExtensionFolderType = 'extn',
	kFontsFolderType = 'font',
	kPreferencesFolderType = 'pref',
	kSystemPreferencesFolderType = 'sprf',
	kTemporaryFolderType = 'temp',
	kChewableItemsFolderType = 'flnt',
	kVolumeRootFolderType = 'root',
	kDomainTopLevelFolderType = 'dtop',
	kDomainLibraryFolderType = 'dlib',
	kUsersFolderType = 'usrs',
	kCurrentUserFolderType = 'cusr',
	kSharedUserDataFolderType = 'sdat',
	kApplicationsFolderType = 'apps',
	kDocumentsFolderType = 'docs',
	kPictureDocumentsFolderType = 'pdoc',
	kMovieDocumentsFolderType = 'mdoc',
	kMusicDocumentsFolderType = 0xB5646F63, /* '\xb5doc' */
	kApplicationSupportFolderType = 'asup',
	kAudioPlugInsFolderType = 'aplg',
	kContextualMenuItemsFolderType = 'cmnu',
	kColorSyncFolderType = 'sync',
	kPrinterDescriptionFolderType = 'ppdf',
	kCachedDataFolderType = 'cach',
	kPreferencePanesFolderType = 'ppan',
	kSpeechFolderType = 'spch',
	kDictionariesFolderType = 'dict',
	kDocumentationFolderType = 'info',
	kFavoritesFolderType = 'favs',
	kKeychainFolderType = 'kchn',
	kFrameworksFolderType = 'fram'
};

/* The volume (domain) and creation arguments of the two functions. */
enum
{
	kOnSystemDisk = -32768,
	kOnAppropriateDisk = -32767,
	kSystemDomain = -32766,
	kLocalDomain = -32765,
	kNetworkDomain = -32764,
	kUserDomain = -32763,
	kClassicDomain = -32762,
	kLastDomainConstant = -32762
};

enum
{
	kCreateFolder = true,
	kDontCreateFolder = false
};

OSStatus FSFindFolder(long vRefNum, OSType folderType, Boolean createFolder, struct FSRef* location);

OSErr DetermineIfPathIsEnclosedByFolder(FSVolumeRefNum domain, OSType folderType, const UInt8* path,
	Boolean leafMightNotExist, Boolean* outResult);

// (in the 64-bit CarbonCore as well, although the header of Apple hides it there)
OSErr FindFolder(FSVolumeRefNum volume, OSType folderType, Boolean createFolder, FSVolumeRefNum* foundVolume, SInt32* foundDirectory);

#if !__LP64__
typedef OSStatus (*FolderManagerNotificationProcPtr)(OSType message, void* arg, void* userRefCon);
typedef FolderManagerNotificationProcPtr FolderManagerNotificationUPP;
FolderManagerNotificationUPP NewFolderManagerNotificationUPP(FolderManagerNotificationProcPtr userRoutine);
void DisposeFolderManagerNotificationUPP(FolderManagerNotificationUPP userUPP);
OSStatus InvokeFolderManagerNotificationUPP(OSType message, void* arg, void* userRefCon, FolderManagerNotificationUPP userUPP);


typedef OSType FolderType;
typedef OSType FolderClass;
typedef OSType FolderLocation;
typedef UInt32 FolderDescFlags;
typedef UInt32 RoutingFlags;

enum {
	kCreateFolderAtBoot = 0x0002,
	kFolderCreatedInvisible = 0x0004,
	kFolderCreatedNameLocked = 0x0008,
	kFolderCreatedAdminPrivs = 0x0010,
	kFolderInUserFolder = 0x0020,
	kFolderTrackedByAlias = 0x0040,
	kFolderInRemoteUserFolderIfAvailable = 0x0080,
	kFolderNeverMatchedInIdentifyFolder = 0x0100,
	kFolderMustStayOnSameVolume = 0x0200,
	kFolderManagerFolderInMacOS9FolderIfMacOSXIsInstalledMask = 0x0400,
	kFolderManagerNotCreatedOnRemoteVolumesMask = 0x0800,
	kFolderManagerNewlyCreatedFolderShouldHaveDotLocalizedCreatedWithinMask = 0x1000,
	kFolderInLocalOrRemoteUserFolder = kFolderInUserFolder | kFolderInRemoteUserFolderIfAvailable
};

enum {
	kRelativeFolder = 0x72656c66, kRedirectedRelativeFolder = 0x7272656c, kSpecialFolder = 0x73706366,
	kBlessedFolder = 0x626c7366, kRootFolder = 0x726f7466, kCurrentUserFolderLocation = 0x63757366
};
enum {
	kFindFolderRedirectionFlagUseDistinctUserFoldersBit = 0,
	kFindFolderRedirectionFlagUseGivenVRefAndDirIDAsUserFolderBit = 1,
	kFindFolderRedirectionFlagsUseGivenVRefNumAndDirIDAsRemoteUserFolderBit = 2,
	kFolderManagerUserRedirectionGlobalsCurrentVersion = 1
};
enum {
	kFindFolderExtendedFlagsDoNotFollowAliasesBit = 0,
	kFindFolderExtendedFlagsDoNotUseUserFolderBit = 1,
	kFindFolderExtendedFlagsUseOtherUserRecord = 0x01000000
};
enum {
	kFolderManagerNotificationMessageUserLogIn = 0x6c6f672b,
	kFolderManagerNotificationMessagePreUserLogIn = 0x6c6f676a,
	kFolderManagerNotificationMessageUserLogOut = 0x6c6f672d,
	kFolderManagerNotificationMessagePostUserLogOut = 0x6c6f6770,
	kFolderManagerNotificationDiscardCachedData = 0x64636865,
	kFolderManagerNotificationMessageLoginStartup = 0x73747570,
	kDoNotRemoveWhenCurrentApplicationQuitsBit = 0,
	kDoNotRemoveWheCurrentApplicationQuitsBit = kDoNotRemoveWhenCurrentApplicationQuitsBit,
	kStopIfAnyNotificationProcReturnsErrorBit = 31
};

#pragma pack(push, 2)
typedef struct FolderDesc {
	Size descSize;
	FolderType foldType;
	FolderDescFlags flags;
	FolderClass foldClass;
	FolderType foldLocation;
	OSType badgeSignature;
	OSType badgeType;
	UInt32 reserved;
	StrFileName name;
} FolderDesc, *FolderDescPtr;

typedef struct FolderRouting {
	Size descSize;
	OSType fileType;
	FolderType routeFromFolder;
	FolderType routeToFolder;
	RoutingFlags flags;
} FolderRouting, *FolderRoutingPtr;

typedef struct FindFolderUserRedirectionGlobals {
	UInt32 version, flags;
	Str31 userName;
	short userNameScript;
	short currentUserFolderVRefNum;
	long currentUserFolderDirID;
	short remoteUserFolderVRefNum;
	long remoteUserFolderDirID;
} FindFolderUserRedirectionGlobals, *FindFolderUserRedirectionGlobalsPtr;
#pragma pack(pop)

OSErr FindFolderExtended(short vRefNum, OSType folderType, Boolean createFolder, UInt32 flags, void* data, short* foundVRefNum, long* foundDirID);
OSErr ReleaseFolder(short vRefNum, OSType folderType);
OSErr FSFindFolderExtended(short vRefNum, OSType folderType, Boolean createFolder, UInt32 flags, void* data, FSRef* foundRef);
OSErr AddFolderDescriptor(FolderType foldType, FolderDescFlags flags, FolderClass foldClass, FolderLocation foldLocation, OSType badgeSignature, OSType badgeType, ConstStrFileNameParam name, Boolean replaceFlag);
OSErr GetFolderDescriptor(FolderType foldType, Size descSize, FolderDesc* foldDesc);
OSErr GetFolderTypes(UInt32 requestedTypeCount, UInt32* totalTypeCount, FolderType* theTypes);
OSErr RemoveFolderDescriptor(FolderType foldType);
OSErr AddFolderRouting(OSType fileType, FolderType routeFromFolder, FolderType routeToFolder, RoutingFlags flags, Boolean replaceFlag);
OSErr RemoveFolderRouting(OSType fileType, FolderType routeFromFolder);
OSErr FindFolderRouting(OSType fileType, FolderType routeFromFolder, FolderType* routeToFolder, RoutingFlags* flags);
OSErr GetFolderRoutings(UInt32 requestedRoutingCount, UInt32* totalRoutingCount, Size routingSize, FolderRouting* theRoutings);
OSErr InvalidateFolderDescriptorCache(short vRefNum, long dirID);
OSErr IdentifyFolder(short vRefNum, long dirID, FolderType* foldType);
OSErr FolderManagerRegisterNotificationProc(FolderManagerNotificationUPP notificationProc, void* refCon, UInt32 options);
OSErr FolderManagerUnregisterNotificationProc(FolderManagerNotificationUPP notificationProc, void* refCon);
OSStatus FolderManagerRegisterCallNotificationProcs(OSType message, void* arg, UInt32 options);

OSErr GetFolderName(short vRefNum, OSType foldType, short* foundVRefNum, StrFileName name);
OSErr FSpDetermineIfSpecIsEnclosedByFolder(short domainOrVRefNum, OSType folderType, const FSSpec* inSpec, Boolean* outResult);
#endif
OSErr FSDetermineIfRefIsEnclosedByFolder(short domainOrVRefNum, OSType folderType, const FSRef* inRef, Boolean* outResult);

#ifdef __cplusplus
}
#endif

#endif
