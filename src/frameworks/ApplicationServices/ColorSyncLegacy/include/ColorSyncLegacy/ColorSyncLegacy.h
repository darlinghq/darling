/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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


#ifndef _ColorSyncLegacy_H_
#define _ColorSyncLegacy_H_

#include <CoreServices/CoreServices.h>

#ifdef __cplusplus
extern "C" {
#endif

#include <ColorSyncLegacy/CMTypes.h>

// 32-bit code has mac68k alignment; the 64-bit records are naturally aligned, as in Apple's header
#ifndef __LP64__
#pragma pack(push, 2)
#endif
enum {
	cmNoProfileBase = 0,
	cmFileBasedProfile = 1,
	cmHandleBasedProfile = 2,
	cmPtrBasedProfile = 3,
	cmProcedureBasedProfile = 4,
	cmPathBasedProfile = 5,
	cmBufferBasedProfile = 6
};

struct CMFileLocation { FSSpec spec; };
struct CMHandleLocation { Handle h; };
struct CMPtrLocation { Ptr p; };
#ifndef __LP64__
struct CMProcedureLocation { CMProfileAccessUPP proc; void *refCon; };
typedef struct CMProcedureLocation CMProcedureLocation;
#endif
#ifdef __LP64__
enum { CS_MAX_PATH = 1024 };
#else
enum { CS_MAX_PATH = 256 };
#endif
enum { cmOriginalProfileLocationSize = 72, cmCurrentProfileLocationSize = 258 };
struct CMPathLocation { char path[CS_MAX_PATH]; };
struct CMBufferLocation { void* buffer; UInt32 size; };
typedef struct CMFileLocation CMFileLocation;
typedef struct CMHandleLocation CMHandleLocation;
typedef struct CMPtrLocation CMPtrLocation;
typedef struct CMPathLocation CMPathLocation;
typedef struct CMBufferLocation CMBufferLocation;

union CMProfLoc {
	CMFileLocation fileLoc;
	CMHandleLocation handleLoc;
	CMPtrLocation ptrLoc;
#ifndef __LP64__
	CMProcedureLocation procLoc;
#endif
	CMPathLocation pathLoc;
	CMBufferLocation bufferLoc;
};
typedef union CMProfLoc CMProfLoc;

struct CMProfileLocation {
	short locType;
	CMProfLoc u;
};
typedef struct CMProfileLocation CMProfileLocation;
#ifndef __LP64__
#pragma pack(pop)
#endif

// The ID of a display, as the legacy calls take it (a CGDirectDisplayID)
typedef UInt32 CMDisplayIDType;

// The current profile of a display; the reference has to be closed with CMCloseProfile(). It is NULL, and an error is
// returned, when the display has no profile.
OSErr CMGetProfileByAVID(CMDisplayIDType theID, CMProfileRef* prof);

// Opens the profile at the location (a file given by its POSIX path, or the profile's data in
// memory) and returns a reference that has to be closed with CMCloseProfile()
OSErr CMOpenProfile(CMProfileRef* prof, const CMProfileLocation* theProfile);
// Closes one reference of the profile. CMCloneProfileRef() adds one.
OSErr CMCloseProfile(CMProfileRef prof);
void CMCloneProfileRef(CMProfileRef prof);

// The search for installed profiles. A record names the header fields that a profile must have: those that searchMask
// selects. The filter, if there is one, is asked about each of the profiles that match and returns true to leave it out.
enum {
	cmMatchAnyProfile = 0x00000000,
	cmMatchProfileCMMType = 0x00000001,
	cmMatchProfileClass = 0x00000002,
	cmMatchDataColorSpace = 0x00000004,
	cmMatchProfileConnectionSpace = 0x00000008,
	cmMatchManufacturer = 0x00000010,
	cmMatchModel = 0x00000020,
	cmMatchAttributes = 0x00000040,
	cmMatchProfileFlags = 0x00000080
};

#pragma pack(push, 2)
struct CMSearchRecord {
	OSType CMMType;
	OSType profileClass;
	OSType dataColorSpace;
	OSType profileConnectionSpace;
	UInt32 deviceManufacturer;
	UInt32 deviceModel;
	UInt32 deviceAttributes[2];
	UInt32 profileFlags;
	UInt32 searchMask;
	CMProfileFilterUPP filter;
};
#pragma pack(pop)
typedef struct CMSearchRecord CMSearchRecord;
typedef CMSearchRecord* CMSearchRecordPtr;
typedef struct OpaqueCMProfileSearchRef* CMProfileSearchRef;

OSErr CMNewProfileSearch(CMSearchRecordPtr searchSpec, void* refCon, UInt32* count, CMProfileSearchRef* searchResult);
// The profiles are numbered from 1; the reference has to be closed with CMCloseProfile()
OSErr CMSearchGetIndProfile(CMProfileSearchRef search, UInt32 index, CMProfileRef* prof);
void CMDisposeProfileSearch(CMProfileSearchRef search);

// The description of the profile, and the script it is written in
OSErr CMGetScriptProfileDescription(CMProfileRef prof, Str255 name, ScriptCode* code);

// Hands the profile's data to the procedure: it is asked to open a spool (cmOpenWriteSpool), to take the data
// (cmWriteSpool) and to close it (cmCloseSpool). cmmNotFound is set to false.

enum {
	cmOpenReadSpool = 1,
	cmOpenWriteSpool = 2,
	cmReadSpool = 3,
	cmWriteSpool = 4,
	cmCloseSpool = 5
};

enum {
	cmOpenReadAccess = 1, cmOpenWriteAccess, cmReadAccess, cmWriteAccess, cmCloseAccess,
	cmCreateNewAccess, cmAbortWriteAccess, cmBeginAccess, cmEndAccess
};

OSErr CMFlattenProfile(CMProfileRef prof, UInt32 flags, CMFlattenUPP proc, void* refCon, Boolean* cmmNotFound);

#ifdef __LP64__
void* CMGetDefaultProfileBySpace(void);
void* CMGetDefaultProfileByUse(void);
void* CMGetSystemProfile(void);
void* CWCheckBitmap(void);
void* CWCheckColors(void);
void* CWConcatColorWorld(void);
void* CWDisposeColorWorld(void);
void* CWMatchBitmap(void);
void* CWMatchColors(void);
void* DisposeCMBitmapCallBackUPP(void);
void* DisposeCMConcatCallBackUPP(void);
void* DisposeCMFlattenUPP(void);
void* DisposeCMProfileAccessUPP(void);
void* InvokeCMBitmapCallBackUPP(void);
void* InvokeCMConcatCallBackUPP(void);
void* InvokeCMFlattenUPP(void);
void* InvokeCMProfileAccessUPP(void);
void* NCWNewColorWorld(void);
void* NewCMBitmapCallBackUPP(void);
void* NewCMConcatCallBackUPP(void);
void* NewCMFlattenUPP(void);
void* NewCMProfileAccessUPP(void);
#endif
void* CMConvertDoubleXYZToD50(void);
void* CMConvertRGBFloatBitmap(void);
void* CMConvertXYZFloatBitmap(void);
void* CMCopyProfile(void);
void* CMCopyProfileDescriptionString(void);
void* CMCopyProfileLocalizedString(void);
void* CMCopyProfileLocalizedStringDictionary(void);
void* CMCountProfileElements(void);
void* CMFloatBitmapMakeChunky(void);
void* CMGetColorSyncVersion(void);
void* CMGetDefaultDevice(void);
void* CMGetDeviceDefaultProfileID(void);
void* CMGetDeviceFactoryProfiles(void);
void* CMGetDeviceInfo(void);
void* CMGetDeviceProfile(void);
void* CMGetDeviceState(void);
void* CMGetDeviceTrackingByUse(void);
void* CMGetGammaByAVID(void);
void* CMGetIndNamedColorValue(void);
void* CMGetIndProfileElement(void);
void* CMGetIndProfileElementInfo(void);
void* CMGetNamedColorIndex(void);
void* CMGetNamedColorInfo(void);
void* CMGetNamedColorName(void);
void* CMGetNamedColorValue(void);
void* CMGetPS2ColorRendering(void);
void* CMGetPS2ColorRenderingIntent(void);
void* CMGetPS2ColorRenderingVMSize(void);
void* CMGetPS2ColorSpace(void);
void* CMGetPartialProfileElement(void);
void* CMGetProfileDescriptions(void);
void* CMGetProfileElement(void);
void* CMGetProfileGamma(void);
void* CMGetProfileHeader(void);
void* CMGetProfileLocation(void);
void* CMGetProfileMD5(void);
void* CMGetProfileRefCount(void);
void* CMGetProfileTransformInfo(void);
void* CMGetSystemProfileAVID(void);
void* CMGetSystemProfilePriv(void);
void* CMIterateCMMInfo(void);
void* CMIterateColorDevices(void);
void* CMIterateColorSyncFolder(void);
void* CMIterateDeviceProfiles(void);
void* CMLaunchControlPanel(void);
void* CMMakeProfile(void);
void* CMMatchFloatBitmap(void);
void* CMNewProfile(void);
void* CMPostLegacyDeviceNotification(void);
void* CMProfileCopyICCData(void);
void* CMProfileElementExists(void);
void* CMProfileModified(void);
void* CMProfileWriteToFile(void);
void* CMRegisterColorDevice(void);
void* CMRemoveProfileElement(void);
void* CMSetDefaultDevice(void);
void* CMSetDeviceDefaultProfileID(void);
void* CMSetDeviceFactoryProfiles(void);
void* CMSetDeviceProfile(void);
void* CMSetDeviceState(void);
void* CMSetDeviceTrackingByUse(void);
void* CMSetGammaByAVID(void);
void* CMSetPartialProfileElement(void);
void* CMSetProfileByAVID(void);
void* CMSetProfileDescriptions(void);
void* CMSetProfileElement(void);
void* CMSetProfileElementReference(void);
void* CMSetProfileElementSize(void);
void* CMSetProfileHeader(void);
void* CMSetProfileLocalizedStringDictionary(void);
void* CMSetSystemProfile(void);
void* CMSetSystemProfileAVID(void);
void* CMUnregisterColorDevice(void);
void* CMUpdateProfile(void);
void* CMValidateProfile(void);
void* CWColorWorldGetProperty(void);
void* CWColorWorldSetProperty(void);
void* CWFillLookupTexture(void);
void* CWGetCMMSignature(void);
void* CWNewLinkProfile(void);
void* CreateCMProfileFromColorSyncProfile(void);
void* CreateColorSyncProfileFromCMProfile(void);
void* DisposeCMMIterateUPP(void);
void* DisposeCMProfileIterateUPP(void);
void* InvokeCMMIterateUPP(void);
void* InvokeCMProfileIterateUPP(void);
void* NCMGetProfileLocation(void);
void* NCWConcatColorWorld(void);
void* NCWNewLinkProfile(void);
void* NewCMMIterateUPP(void);
void* NewCMProfileIterateUPP(void);
void* _CMGetProfileOfSuite(void);
void* _CMLoadProfileLutsByAVID(void);
void* _CMProfileGetProperty(void);
void* _CMProfileSetProperty(void);
void* _CWColorWorldGetProperty(void);
void* _CWColorWorldSetProperty(void);

#ifdef __cplusplus
}
#endif

#include <ColorSyncLegacy/CMApplication.h>

#endif
