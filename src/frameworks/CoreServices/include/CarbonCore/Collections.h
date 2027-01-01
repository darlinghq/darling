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

#ifndef COLLECTIONS_H_
#define COLLECTIONS_H_
#include "MacTypes.h"

#ifdef __cplusplus
extern "C" {
#endif

// The Collection Manager (deprecated since Mac OS X 10.8): a collection holds items, each with a four-character tag, an ID
// that is unique among the items of the tag, a block of data and attribute bits.

enum {
	kCollectionDontWantTag = 0,
	kCollectionDontWantId = 0,
	kCollectionDontWantSize = 0,
	kCollectionDontWantAttributes = 0,
	kCollectionDontWantIndex = 0,
	kCollectionDontWantData = 0
};

enum {
	kCollectionNoAttributes = 0x00000000,
	kCollectionAllAttributes = (int) 0xFFFFFFFF,
	kCollectionUserAttributes = 0x0000FFFF,
	kCollectionDefaultAttributes = 0x40000000
};

// Bits 16 to 31 are reserved for the Collection Manager; only bit 31 (lock) and bit 30 (persistence) have a meaning
enum {
	kCollectionPersistenceBit = 30,
	kCollectionLockBit = 31,
	kCollectionPersistenceMask = 1UL << kCollectionPersistenceBit,
	kCollectionLockMask = 1UL << kCollectionLockBit
};

// Imported into Swift as CollectionRef: a clang type named Collection would hide the standard library's Collection protocol
// in every Swift module that imports CoreServices headers (the Foundation overlay among them).
typedef struct OpaqueCollection* Collection __attribute__((swift_name("CollectionRef")));
typedef FourCharCode CollectionTag;

#if !__LP64__
typedef OSErr (*CollectionFlattenProcPtr)(SInt32 size, void* data, void* refCon);
typedef OSErr (*CollectionExceptionProcPtr)(Collection c, OSErr status);
typedef CollectionFlattenProcPtr CollectionFlattenUPP;
typedef CollectionExceptionProcPtr CollectionExceptionUPP;
CollectionFlattenUPP NewCollectionFlattenUPP(CollectionFlattenProcPtr userRoutine);
CollectionExceptionUPP NewCollectionExceptionUPP(CollectionExceptionProcPtr userRoutine);
void DisposeCollectionFlattenUPP(CollectionFlattenUPP userUPP);
void DisposeCollectionExceptionUPP(CollectionExceptionUPP userUPP);
OSErr InvokeCollectionFlattenUPP(SInt32 size, void* data, void* refCon, CollectionFlattenUPP userUPP);
OSErr InvokeCollectionExceptionUPP(Collection c, OSErr status, CollectionExceptionUPP userUPP);
CollectionExceptionUPP GetCollectionExceptionProc(Collection c);
void SetCollectionExceptionProc(Collection c, CollectionExceptionUPP exceptionProc);
OSErr AddCollectionItemHdl(Collection aCollection, CollectionTag tag, SInt32 id, Handle itemData);
OSErr GetCollectionItemHdl(Collection aCollection, CollectionTag tag, SInt32 id, Handle itemData);
OSErr ReplaceIndexedCollectionItemHdl(Collection aCollection, SInt32 index, Handle itemData);
OSErr GetIndexedCollectionItemHdl(Collection aCollection, SInt32 index, Handle itemData);
OSErr FlattenCollection(Collection c, CollectionFlattenUPP flattenProc, void* refCon);
OSErr FlattenPartialCollection(Collection c, CollectionFlattenUPP flattenProc, void* refCon,
	SInt32 whichAttributes, SInt32 matchingAttributes);
OSErr UnflattenCollection(Collection c, CollectionFlattenUPP flattenProc, void* refCon);
Collection GetNewCollection(SInt16 collectionID);
OSErr FlattenCollectionToHdl(Collection aCollection, Handle flattened);
OSErr UnflattenCollectionFromHdl(Collection aCollection, Handle flattened);
#endif

Collection NewCollection(void);
void DisposeCollection(Collection c);
Collection CloneCollection(Collection c);
SInt32 CountCollectionOwners(Collection c);
OSStatus RetainCollection(Collection c);
OSStatus ReleaseCollection(Collection c);
ItemCount GetCollectionRetainCount(Collection c);
Collection CopyCollection(Collection srcCollection, Collection dstCollection);
SInt32 GetCollectionDefaultAttributes(Collection c);
void SetCollectionDefaultAttributes(Collection c, SInt32 whichAttributes, SInt32 newAttributes);
SInt32 CountCollectionItems(Collection c);
OSErr AddCollectionItem(Collection c, CollectionTag tag, SInt32 id, SInt32 itemSize, const void* itemData);
OSErr GetCollectionItem(Collection c, CollectionTag tag, SInt32 id, SInt32* itemSize, void* itemData);
OSErr RemoveCollectionItem(Collection c, CollectionTag tag, SInt32 id);
OSErr SetCollectionItemInfo(Collection c, CollectionTag tag, SInt32 id, SInt32 whichAttributes, SInt32 newAttributes);
OSErr GetCollectionItemInfo(Collection c, CollectionTag tag, SInt32 id, SInt32* itemIndex, SInt32* itemSize, SInt32* attributes);
OSErr ReplaceIndexedCollectionItem(Collection c, SInt32 itemIndex, SInt32 itemSize, const void* itemData);
OSErr GetIndexedCollectionItem(Collection c, SInt32 itemIndex, SInt32* itemSize, void* itemData);
OSErr RemoveIndexedCollectionItem(Collection c, SInt32 itemIndex);
OSErr SetIndexedCollectionItemInfo(Collection c, SInt32 itemIndex, SInt32 whichAttributes, SInt32 newAttributes);
OSErr GetIndexedCollectionItemInfo(Collection c, SInt32 itemIndex, CollectionTag* tag, SInt32* id, SInt32* itemSize, SInt32* attributes);
Boolean CollectionTagExists(Collection c, CollectionTag tag);
SInt32 CountCollectionTags(Collection c);
OSErr GetIndexedCollectionTag(Collection c, SInt32 tagIndex, CollectionTag* tag);
SInt32 CountTaggedCollectionItems(Collection c, CollectionTag tag);
OSErr GetTaggedCollectionItem(Collection c, CollectionTag tag, SInt32 whichItem, SInt32* itemSize, void* itemData);
OSErr GetTaggedCollectionItemInfo(Collection c, CollectionTag tag, SInt32 whichItem, SInt32* id, SInt32* itemIndex, SInt32* itemSize, SInt32* attributes);
void PurgeCollection(Collection c, SInt32 whichAttributes, SInt32 matchingAttributes);
void PurgeCollectionTag(Collection c, CollectionTag tag);
// swift_private: a Swift function called EmptyCollection would hide the standard library's EmptyCollection type
void EmptyCollection(Collection c) __attribute__((swift_private));

#ifdef __cplusplus
}
#endif

#endif
