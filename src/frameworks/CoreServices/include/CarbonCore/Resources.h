/*
This file is part of Darling.

Copyright (C) 2020 Lubos Dolezel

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


#ifndef _CS_RESOURCES_H
#define _CS_RESOURCES_H
#include <CarbonCore/Files.h>
#include <CoreServices/MacTypes.h>
#include <CoreServices/FileManager.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
	kResFileNotOpened = -1,
	kSystemResFile = 0,
};

enum {
	resSysHeap = 64,
	resPurgeable = 32,
	resLocked = 16,
	resProtected = 8,
	resPreload = 4,
	resChanged = 2,
};

// The attributes of a resource file (GetResFileAttrs)
enum {
	mapReadOnly = 128,
	mapCompact = 64,
	mapChanged = 32,
};

typedef SInt16 ResID;
typedef SInt16 ResAttributes;
typedef SInt16 ResFileAttributes;
typedef SInt16 ResourceCount;
typedef SInt16 ResourceIndex;
typedef FSIORefNum ResFileRefNum;

void CloseResFile(ResFileRefNum refNum);
OSErr ResError(void);
ResFileRefNum CurResFile(void);
ResFileRefNum HomeResFile(Handle resource);
void UseResFile(ResFileRefNum ref);

// The resource chain: the open resource files that lookups search, topmost first.
typedef SInt16 RsrcChainLocation;
enum {
	kRsrcChainBelowSystemMap = 0,
	kRsrcChainBelowApplicationMap = 1,
	kRsrcChainAboveApplicationMap = 2,
	kRsrcChainAboveAllMaps = 4,
};

// resFNotFound, with *refNum 0, when the chain is empty
OSErr GetTopResourceFile(ResFileRefNum* refNum);
// noErr with *nextRefNum 0 at the end of the chain; resFNotFound, with 0, when curRefNum is not in the chain
OSErr GetNextResourceFile(ResFileRefNum curRefNum, ResFileRefNum* nextRefNum);
// kRsrcChainBelowSystemMap is refused (paramErr); the locations relative to the application's resource map need that map
// in the chain (resFNotFound otherwise)
OSErr InsertResourceFile(ResFileRefNum refNum, RsrcChainLocation where);
// resFNotFound when the file is not in the chain
OSErr DetachResourceFile(ResFileRefNum refNum);
Boolean FSResourceFileAlreadyOpen(const FSRef* resourceFileRef, Boolean* inChain, ResFileRefNum* refNum);

// NOTE: What's the difference between CountTypes() and Count1Types()?
// CountTypes() applies to *all* open resource files.
// Count1Types() applies to CurResFile() only.

ResourceCount CountTypes(void);
ResourceCount Count1Types(void);

// NOTE: Indexes start from 1!

void GetIndType(ResType* type, ResourceIndex index);
void Get1IndType(ResType* type, ResourceIndex index);

void SetResLoad(Boolean load);
Boolean LMGetResLoad(void);
void LMSetResLoad(Boolean value);
// The reference number of the System file's resource map: kSystemResFile, the number that stands for the System file
SInt16 LMGetSysMap(void);
SInt16 LMGetResErr(void);
void LMSetResErr(SInt16 value);

ResourceCount CountResources(ResType type);
ResourceCount Count1Resources(ResType type);

Handle GetIndResource(ResType type, ResourceIndex index);
Handle Get1IndResource(ResType type, ResourceIndex index);

Handle GetResource(ResType type, ResID resId);
Handle Get1Resource(ResType type, ResID resId);

Handle GetNamedResource(ResType type, ConstStr255Param name);
Handle Get1NamedResource(ResType type, ConstStr255Param name);
Handle GetNextFOND(Handle fondHandle);

void LoadResource(Handle res);
#if !__LP64__
typedef void (*ResErrProcPtr)(OSErr thErr);
typedef ResErrProcPtr ResErrUPP;
ResErrUPP NewResErrUPP(ResErrProcPtr userRoutine);
void DisposeResErrUPP(ResErrUPP userUPP);
void InvokeResErrUPP(OSErr thErr, ResErrUPP userUPP);
void MacLoadResource(Handle theResource);
#endif
void ReleaseResource(Handle res);
void DetachResource(Handle res);

ResID UniqueID(ResType type);
ResID Unique1ID(ResType type);

ResAttributes GetResAttrs(Handle res);
void GetResInfo(Handle res, ResID* resId, ResType* type, Str255 name);
void SetResInfo(Handle res, ResID theID, ConstStr255Param name);

void AddResource(Handle data, ResType type, ResID resId, ConstStr255Param name);
long GetResourceSizeOnDisk(Handle res);

#if !__LP64__
Boolean FSpResourceFileAlreadyOpen(const FSSpec* resourceFile, Boolean* inChain, SInt16* refNum);
OSErr FSpOpenOrphanResFile(const FSSpec* spec, SignedByte permission, SInt16* refNum);
ResFileRefNum FSpOpenResFile(const FSSpec* spec, SInt8 permission);
ResFileRefNum HOpenResFile(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName, SInt8 permission);
void FSpCreateResFile(const FSSpec* spec, OSType creator, OSType fileType, ScriptCode scriptTag);
void HCreateResFile(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName);
void CreateResFile(ConstStr255Param fileName);
ResFileRefNum OpenResFile(ConstStr255Param fileName);
ResFileRefNum OpenRFPerm(ConstStr255Param fileName, FSVolumeRefNum vRefNum, SInt8 permission);
#endif
long GetMaxResourceSize(Handle res);
#if !__LP64__
// The offset of the resource's reference list entry from the start of its file's resource map (Inside Macintosh: More Macintosh Toolbox,
// Resource Manager); 0 for a resource that has no entry in the map that was read, or with ResError() resNotFound for no resource handle.
long RsrcMapEntry(Handle res);
#endif

void SetResAttrs(Handle res, ResAttributes attrs);
void ChangedResource(Handle res);
void RemoveResource(Handle res);
void UpdateResFile(ResFileRefNum refNum);
void WriteResource(Handle res);

void SetResPurge(Boolean install);

ResFileAttributes GetResFileAttrs(ResFileRefNum refNum);
void SetResFileAttrs(ResFileRefNum refNum, ResFileAttributes attrs);

void ReadPartialResource(Handle res, long offset, void* buffer, long count);
void WritePartialResource(Handle res, long offset, const void* buffer, long count);

void SetResourceSize(Handle res, long size);

ResFileRefNum FSOpenResFile(const FSRef* ref, SInt8 permission);
void FSCreateResFile(const FSRef* parentDir, UniCharCount nameLength, const UniChar* name,
	FSCatalogInfoBitmap whichInfo, const FSCatalogInfo* catalogInfo, FSRef* newRef, FSSpecPtr newSpec);
OSErr FSCreateResourceFile(const FSRef* parentDir, UniCharCount nameLength, const UniChar* name,
	FSCatalogInfoBitmap whichInfo, const FSCatalogInfo* catalolgInfo,
	UniCharCount forkNameLength, const UniChar* forkName,
	FSRef* newRef, FSSpecPtr newSpec);
OSErr FSCreateResourceFork(const FSRef* ref, UniCharCount forkNameLength, const UniChar* forkName, UInt32 flags);
OSErr FSOpenResourceFile(const FSRef* ref, UniCharCount forkNameLength, const UniChar* forkName, SInt8 permissions, ResFileRefNum* refNum);

// Private SPI (signatures inferred from callers such as Font Book).
// Opens a resource file read-only and makes it current; *mappedData is set to NULL (no mapping).
OSErr FSOpenResourceFileMapped(const FSRef* ref, UniCharCount forkNameLength, const UniChar* forkName, void** mappedData, ResFileRefNum* refNum);

typedef struct __RMMappedFile* RMMappedFileRef;
OSErr RMNewMappedRefFromMappedFork(const void* forkData, UInt64 forkSize, RMMappedFileRef* mappedRef);
ResourceCount RMGetResourceCount(RMMappedFileRef mappedRef, ResType type);
void* RMGetIndexedResource(RMMappedFileRef mappedRef, ResType type, ResourceIndex index, void** resourceData, ResID* resourceID, StringPtr resourceName);
UInt64 RMGetResourceSize(void* resource);
void RMDisposeMappedFileRef(RMMappedFileRef mappedRef);

// TODO: More 32-bit only crap

#ifdef __cplusplus
}
#endif

#endif
