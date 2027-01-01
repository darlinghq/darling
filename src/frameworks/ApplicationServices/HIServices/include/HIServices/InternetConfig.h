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

/* Internet Config: the user's Internet preferences, the file type mappings and URL launching. */

#ifndef _HISERVICES_INTERNETCONFIG_H_
#define _HISERVICES_INTERNETCONFIG_H_

#include <CoreServices/MacTypes.h>
#include <CarbonCore/Aliases.h>
#include <CarbonCore/Files.h>
#include <AE/AEDataModel.h>
#include <AE/AppleEvents.h>

#ifdef __cplusplus
extern "C" {
#endif

#pragma pack(push, 2)

enum {
	icPrefNotFoundErr = -666,
	icPermErr = -667,
	icPrefDataErr = -668,
	icInternalErr = -669,
	icTruncatedErr = -670,
	icNoMoreWritersErr = -671,
	icNothingToOverrideErr = -672,
	icNoURLErr = -673,
	icConfigNotFoundErr = -674,
	icConfigInappropriateErr = -675,
	icProfileNotFoundErr = -676,
	icTooManyProfilesErr = -677
};

enum {
	kICComponentInterfaceVersion4 = 0x00040000,
	kICComponentInterfaceVersion = kICComponentInterfaceVersion4
};

typedef struct OpaqueICInstance *ICInstance;

struct ICDirSpec {
	short vRefNum;
	long dirID;
};
typedef struct ICDirSpec ICDirSpec;
typedef ICDirSpec ICDirSpecArray[4];
typedef ICDirSpecArray *ICDirSpecArrayPtr;

typedef UInt32 ICAttr;
enum {
	kICAttrLockedBit = 0,
	kICAttrVolatileBit = 1,
	kICAttrNoChange = (int)0xFFFFFFFF,
	kICAttrLockedMask = 0x00000001,
	kICAttrVolatileMask = 0x00000002
};

typedef UInt8 ICPerm;
enum {
	icNoPerm = 0,
	icReadOnlyPerm = 1,
	icReadWritePerm = 2
};

typedef SInt32 ICProfileID;
typedef ICProfileID *ICProfileIDPtr;
enum { kICNilProfileID = 0 };

struct ICFontRecord {
	short size;
	UInt8 face;
	char pad;
	Str255 font;
};
typedef struct ICFontRecord ICFontRecord;

struct ICCharTable {
	unsigned char netToMac[256];
	unsigned char macToNet[256];
};
typedef struct ICCharTable ICCharTable;

struct ICAppSpec {
	OSType fCreator;
	Str63 name;
};
typedef struct ICAppSpec ICAppSpec;
typedef ICAppSpec *ICAppSpecPtr;
typedef ICAppSpecPtr *ICAppSpecHandle;

struct ICAppSpecList {
	short numberOfItems;
	ICAppSpec appSpecs[1];
};
typedef struct ICAppSpecList ICAppSpecList;
typedef ICAppSpecList *ICAppSpecListPtr;
typedef ICAppSpecListPtr *ICAppSpecListHandle;

struct ICFileSpec {
	Str31 volName;
	SInt32 volCreationDate;
	FSSpec fss;
	AliasRecord alias;
};
typedef struct ICFileSpec ICFileSpec;

typedef SInt32 ICMapEntryFlags;
typedef SInt16 ICFixedLength;

struct ICMapEntry {
	short totalLength;
	ICFixedLength fixedLength;
	short version;
	OSType fileType;
	OSType fileCreator;
	OSType postCreator;
	ICMapEntryFlags flags;
	Str255 extension;
	Str255 creatorAppName;
	Str255 postAppName;
	Str255 MIMEType;
	Str255 entryName;
};
typedef struct ICMapEntry ICMapEntry;
typedef ICMapEntry *ICMapEntryPtr;
typedef ICMapEntryPtr *ICMapEntryHandle;

enum { kICMapFixedLength = 22 };
enum {
	kICMapBinaryMask = 0x00000001,
	kICMapResourceForkMask = 0x00000002,
	kICMapDataForkMask = 0x00000004,
	kICMapPostMask = 0x00000008,
	kICMapNotIncomingMask = 0x00000010,
	kICMapNotOutgoingMask = 0x00000020
};

typedef SInt16 ICServiceEntryFlags;
struct ICServiceEntry {
	Str255 name;
	short port;
	ICServiceEntryFlags flags;
};
typedef struct ICServiceEntry ICServiceEntry;

struct ICServices {
	short count;
	ICServiceEntry services[1];
};
typedef struct ICServices ICServices;

enum {
	kICComponentType = 'PREF',
	kICComponentSubType = 'ICAp',
	kICComponentManufacturer = 'JPQE'
};

/* Well-known preference keys (Pascal strings in Mac Roman; \245 is the bullet that separates a key from its qualifier) */
#define kICEmail "\pEmail"
#define kICRealName "\pRealName"
#define kICWWWHomePage "\pWWWHomePage"
#define kICMapping "\pMapping"
#define kICServices "\pServices"
#define kICHelper "\pHelper\245"
#define kICHelperDesc "\pHelperDesc\245"
#define kICHelperList "\pHelperList\245"
#define kICDownloadFolder "\pDownloadFolder"
#define kICCharacterSet "\pCharacterSet"
#define kICMailAccount "\pMailAccount"
#define kICSMTPHost "\pSMTPHost"
#define kICHTTPProxyHost "\pHTTPProxyHost"
#define kICUseHTTPProxy "\pUseHTTPProxy"

OSStatus ICStart(ICInstance *inst, OSType signature);
OSStatus ICStop(ICInstance inst);
OSStatus ICGetVersion(ICInstance inst, long whichVersion, UInt32 *version);
OSStatus ICGetConfigName(ICInstance inst, Boolean longname, Str255 name);
OSStatus ICGetSeed(ICInstance inst, long *seed);
OSStatus ICGetPerm(ICInstance inst, ICPerm *perm);
OSStatus ICBegin(ICInstance inst, ICPerm perm);
OSStatus ICGetPref(ICInstance inst, ConstStr255Param key, ICAttr *attr, void *buf, long *size);
OSStatus ICSetPref(ICInstance inst, ConstStr255Param key, ICAttr attr, const void *buf, long size);
OSStatus ICFindPrefHandle(ICInstance inst, ConstStr255Param key, ICAttr *attr, Handle prefh);
OSStatus ICGetPrefHandle(ICInstance inst, ConstStr255Param key, ICAttr *attr, Handle *prefh);
OSStatus ICSetPrefHandle(ICInstance inst, ConstStr255Param key, ICAttr attr, Handle prefh);
OSStatus ICCountPref(ICInstance inst, long *count);
OSStatus ICGetIndPref(ICInstance inst, long index, Str255 key);
OSStatus ICDeletePref(ICInstance inst, ConstStr255Param key);
OSStatus ICEnd(ICInstance inst);
OSStatus ICGetDefaultPref(ICInstance inst, ConstStr255Param key, Handle prefh);
OSStatus ICEditPreferences(ICInstance inst, ConstStr255Param key);
OSStatus ICLaunchURL(ICInstance inst, ConstStr255Param hint, const void *data, long len, long *selStart, long *selEnd);
OSStatus ICParseURL(ICInstance inst, ConstStr255Param hint, const void *data, long len, long *selStart, long *selEnd, Handle url);
OSStatus ICCreateGURLEvent(ICInstance inst, OSType helperCreator, Handle urlH, AppleEvent *theEvent);
OSStatus ICSendGURLEvent(ICInstance inst, AppleEvent *theEvent);
OSStatus ICMapFilename(ICInstance inst, ConstStr255Param filename, ICMapEntry *entry);
OSStatus ICMapTypeCreator(ICInstance inst, OSType fType, OSType fCreator, ConstStr255Param filename, ICMapEntry *entry);
OSStatus ICMapEntriesFilename(ICInstance inst, Handle entries, ConstStr255Param filename, ICMapEntry *entry);
OSStatus ICMapEntriesTypeCreator(ICInstance inst, Handle entries, OSType fType, OSType fCreator, ConstStr255Param filename,
	ICMapEntry *entry);
OSStatus ICCountMapEntries(ICInstance inst, Handle entries, long *count);
OSStatus ICGetIndMapEntry(ICInstance inst, Handle entries, long index, long *pos, ICMapEntry *entry);
OSStatus ICGetMapEntry(ICInstance inst, Handle entries, long pos, ICMapEntry *entry);
OSStatus ICSetMapEntry(ICInstance inst, Handle entries, long pos, const ICMapEntry *entry);
OSStatus ICDeleteMapEntry(ICInstance inst, Handle entries, long pos);
OSStatus ICAddMapEntry(ICInstance inst, Handle entries, const ICMapEntry *entry);
OSStatus ICGetCurrentProfile(ICInstance inst, ICProfileID *currentProfile);
OSStatus ICSetCurrentProfile(ICInstance inst, ICProfileID newProfile);
OSStatus ICCountProfiles(ICInstance inst, long *count);
OSStatus ICGetIndProfile(ICInstance inst, long index, ICProfileID *thisProfile);
OSStatus ICGetProfileName(ICInstance inst, ICProfileID thisProfile, Str255 name);
OSStatus ICSetProfileName(ICInstance inst, ICProfileID thisProfile, ConstStr255Param name);
OSStatus ICAddProfile(ICInstance inst, ICProfileID prototypeProfile, ICProfileID *newProfile);
OSStatus ICDeleteProfile(ICInstance inst, ICProfileID thisProfile);

#pragma pack(pop)

#ifdef __cplusplus
}
#endif

#endif
