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

#include <CarbonCore/Collections.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/MixedModeCallable.h>
#include <CarbonCore/Resources.h>
#include <string.h>
// the library exports the calls only: the templates and the record type stay private
#pragma GCC visibility push(hidden)
#include <algorithm>
#include <memory>
#include <mutex>
#include <limits>
#include <vector>

// Inference (no public source gives them): the items of a collection are kept, and indexed from 1, in the order they were
// added, and a tag is indexed in the order of its first item; AddCollectionItem of an existing (tag, ID) replaces the data
// in place; PurgeCollectionTag removes the unlocked items of the tag.
struct OpaqueCollection
{
	struct Item
	{
		CollectionTag tag;
		SInt32 id;
		SInt32 attributes;
		std::vector<unsigned char> data;
	};

	std::mutex lock;
	std::vector<Item> items;
	SInt32 defaultAttributes = kCollectionDefaultAttributes;
	ItemCount retainCount = 1;
#if !__LP64__
	CollectionExceptionUPP exceptionProc = nullptr;
#endif
};

namespace
{
using Item = OpaqueCollection::Item;

SInt32 mergeAttributes(SInt32 old, SInt32 which, SInt32 value)
{
	return (old & ~which) | (value & which);
}

bool locked(const Item& item)
{
	return (item.attributes & kCollectionLockMask) != 0;
}

std::vector<Item>::iterator find(OpaqueCollection* c, CollectionTag tag, SInt32 id)
{
	return std::find_if(c->items.begin(), c->items.end(), [&](const Item& i) { return i.tag == tag && i.id == id; });
}

// The item of a 1-based index
Item* indexed(OpaqueCollection* c, SInt32 index)
{
	return index >= 1 && (size_t) index <= c->items.size() ? &c->items[index - 1] : nullptr;
}

// The itemIndex-th item of tag whichItem (1-based), or null
Item* tagged(OpaqueCollection* c, CollectionTag tag, SInt32 whichItem, SInt32* index)
{
	SInt32 n = 0;
	for (size_t i = 0; i < c->items.size(); i++)
	{
		if (c->items[i].tag != tag || ++n != whichItem)
			continue;
		if (index)
			*index = (SInt32) i + 1;
		return &c->items[i];
	}
	return nullptr;
}

void report(const Item& item, SInt32 index, SInt32* itemIndex, SInt32* itemSize, SInt32* attributes)
{
	if (itemIndex)
		*itemIndex = index;
	if (itemSize)
		*itemSize = (SInt32) item.data.size();
	if (attributes)
		*attributes = item.attributes;
}

void readData(const Item& item, SInt32* itemSize, void* itemData)
{
	if (itemSize)
		*itemSize = (SInt32) item.data.size();
	if (itemData && !item.data.empty())
		memcpy(itemData, item.data.data(), item.data.size());
}

OSErr writeData(Item& item, SInt32 itemSize, const void* itemData)
{
	if (itemSize < 0)
		return paramErr;
	if (itemSize > 0 && !itemData)
		return paramErr;
	if (locked(item))
		return collectionItemLockedErr;
	if (itemSize == 0)
		item.data.clear();
	else
	{
		const auto* bytes = static_cast<const unsigned char*>(itemData);
		try
		{
			item.data.assign(bytes, bytes + itemSize);
		}
		catch (const std::bad_alloc&)
		{
			return memFullErr;
		}
	}
	return noErr;
}
}

#pragma GCC visibility pop

#define WITH(c) if (!(c)) return paramErr; std::unique_lock<std::mutex> guard((c)->lock)

static OSErr collectionResult(Collection c, std::unique_lock<std::mutex>& guard, OSErr result)
{
#if !__LP64__
	CollectionExceptionUPP proc = c->exceptionProc;
	if (result != noErr && proc)
	{
		guard.unlock();
		return InvokeCollectionExceptionUPP(c, result, proc);
	}
#else
	(void) c;
	(void) guard;
#endif
	return result;
}

// An error of a call that does not hold the lock of the collection
static OSErr reportError(Collection c, OSErr result)
{
	std::unique_lock<std::mutex> guard(c->lock);
	return collectionResult(c, guard, result);
}

extern "C" {

Collection NewCollection(void)
{
	return new OpaqueCollection;
}

void DisposeCollection(Collection c)
{
	ReleaseCollection(c);
}

Collection CloneCollection(Collection c)
{
	if (!c)
		return nullptr;
	std::lock_guard<std::mutex> guard(c->lock);
	OpaqueCollection* copy = new OpaqueCollection;
	copy->items = c->items;
	copy->defaultAttributes = c->defaultAttributes;
	return copy;
}

SInt32 CountCollectionOwners(Collection c)
{
	return c ? (SInt32) GetCollectionRetainCount(c) : 0;
}

OSStatus RetainCollection(Collection c)
{
	WITH(c);
	c->retainCount++;
	return noErr;
}

OSStatus ReleaseCollection(Collection c)
{
	if (!c)
		return paramErr;
	bool last;
	{
		std::lock_guard<std::mutex> guard(c->lock);
		last = --c->retainCount == 0;
	}
	if (last)
		delete c;
	return noErr;
}

ItemCount GetCollectionRetainCount(Collection c)
{
	if (!c)
		return 0;
	std::lock_guard<std::mutex> guard(c->lock);
	return c->retainCount;
}

Collection CopyCollection(Collection srcCollection, Collection dstCollection)
{
	if (!srcCollection)
		return nullptr;
	if (srcCollection == dstCollection)
		return dstCollection;
	if (!dstCollection)
		return CloneCollection(srcCollection);
	// the same order in every call, so that two threads copying in opposite directions cannot deadlock
	std::scoped_lock guard(srcCollection->lock, dstCollection->lock);
	dstCollection->items = srcCollection->items;
	dstCollection->defaultAttributes = srcCollection->defaultAttributes;
	return dstCollection;
}

SInt32 GetCollectionDefaultAttributes(Collection c)
{
	if (!c)
		return 0;
	std::lock_guard<std::mutex> guard(c->lock);
	return c->defaultAttributes;
}

void SetCollectionDefaultAttributes(Collection c, SInt32 whichAttributes, SInt32 newAttributes)
{
	if (!c)
		return;
	std::lock_guard<std::mutex> guard(c->lock);
	c->defaultAttributes = mergeAttributes(c->defaultAttributes, whichAttributes, newAttributes);
}

SInt32 CountCollectionItems(Collection c)
{
	if (!c)
		return 0;
	std::lock_guard<std::mutex> guard(c->lock);
	return (SInt32) c->items.size();
}

OSErr AddCollectionItem(Collection c, CollectionTag tag, SInt32 id, SInt32 itemSize, const void* itemData)
{
	WITH(c);
	auto it = find(c, tag, id);
	if (it != c->items.end())
		return collectionResult(c, guard, writeData(*it, itemSize, itemData));
	Item item;
	item.tag = tag;
	item.id = id;
	item.attributes = c->defaultAttributes;
	OSErr err = writeData(item, itemSize, itemData);
	if (err == noErr)
	{
		try
		{
			c->items.push_back(std::move(item));
		}
		catch (const std::bad_alloc&)
		{
			err = memFullErr;
		}
	}
	return collectionResult(c, guard, err);
}

OSErr GetCollectionItem(Collection c, CollectionTag tag, SInt32 id, SInt32* itemSize, void* itemData)
{
	WITH(c);
	auto it = find(c, tag, id);
	if (it == c->items.end())
		return collectionResult(c, guard, collectionItemNotFoundErr);
	readData(*it, itemSize, itemData);
	return noErr;
}

OSErr RemoveCollectionItem(Collection c, CollectionTag tag, SInt32 id)
{
	WITH(c);
	auto it = find(c, tag, id);
	if (it == c->items.end())
		return collectionResult(c, guard, collectionItemNotFoundErr);
	if (locked(*it))
		return collectionResult(c, guard, collectionItemLockedErr);
	c->items.erase(it);
	return noErr;
}

OSErr SetCollectionItemInfo(Collection c, CollectionTag tag, SInt32 id, SInt32 whichAttributes, SInt32 newAttributes)
{
	WITH(c);
	auto it = find(c, tag, id);
	if (it == c->items.end())
		return collectionResult(c, guard, collectionItemNotFoundErr);
	it->attributes = mergeAttributes(it->attributes, whichAttributes, newAttributes);
	return noErr;
}

OSErr GetCollectionItemInfo(Collection c, CollectionTag tag, SInt32 id, SInt32* itemIndex, SInt32* itemSize, SInt32* attributes)
{
	WITH(c);
	auto it = find(c, tag, id);
	if (it == c->items.end())
		return collectionResult(c, guard, collectionItemNotFoundErr);
	report(*it, (SInt32) (it - c->items.begin()) + 1, itemIndex, itemSize, attributes);
	return noErr;
}

OSErr ReplaceIndexedCollectionItem(Collection c, SInt32 itemIndex, SInt32 itemSize, const void* itemData)
{
	WITH(c);
	Item* item = indexed(c, itemIndex);
	return collectionResult(c, guard, item ? writeData(*item, itemSize, itemData) : (OSErr) collectionIndexRangeErr);
}

OSErr GetIndexedCollectionItem(Collection c, SInt32 itemIndex, SInt32* itemSize, void* itemData)
{
	WITH(c);
	Item* item = indexed(c, itemIndex);
	if (!item)
		return collectionResult(c, guard, collectionIndexRangeErr);
	readData(*item, itemSize, itemData);
	return noErr;
}

OSErr RemoveIndexedCollectionItem(Collection c, SInt32 itemIndex)
{
	WITH(c);
	Item* item = indexed(c, itemIndex);
	if (!item)
		return collectionResult(c, guard, collectionIndexRangeErr);
	if (locked(*item))
		return collectionResult(c, guard, collectionItemLockedErr);
	c->items.erase(c->items.begin() + (itemIndex - 1));
	return noErr;
}

OSErr SetIndexedCollectionItemInfo(Collection c, SInt32 itemIndex, SInt32 whichAttributes, SInt32 newAttributes)
{
	WITH(c);
	Item* item = indexed(c, itemIndex);
	if (!item)
		return collectionResult(c, guard, collectionIndexRangeErr);
	item->attributes = mergeAttributes(item->attributes, whichAttributes, newAttributes);
	return noErr;
}

OSErr GetIndexedCollectionItemInfo(Collection c, SInt32 itemIndex, CollectionTag* tag, SInt32* id, SInt32* itemSize, SInt32* attributes)
{
	WITH(c);
	Item* item = indexed(c, itemIndex);
	if (!item)
		return collectionResult(c, guard, collectionIndexRangeErr);
	if (tag)
		*tag = item->tag;
	if (id)
		*id = item->id;
	report(*item, itemIndex, nullptr, itemSize, attributes);
	return noErr;
}

Boolean CollectionTagExists(Collection c, CollectionTag tag)
{
	return CountTaggedCollectionItems(c, tag) > 0;
}

// The tags in the order of their first item
static std::vector<CollectionTag> distinctTags(const OpaqueCollection* c)
{
	std::vector<CollectionTag> tags;
	for (const Item& item : c->items)
		if (std::find(tags.begin(), tags.end(), item.tag) == tags.end())
			tags.push_back(item.tag);
	return tags;
}

SInt32 CountCollectionTags(Collection c)
{
	if (!c)
		return 0;
	std::lock_guard<std::mutex> guard(c->lock);
	return (SInt32) distinctTags(c).size();
}

OSErr GetIndexedCollectionTag(Collection c, SInt32 tagIndex, CollectionTag* tag)
{
	WITH(c);
	std::vector<CollectionTag> tags = distinctTags(c);
	if (tagIndex < 1 || (size_t) tagIndex > tags.size())
		return collectionResult(c, guard, collectionIndexRangeErr);
	if (tag)
		*tag = tags[tagIndex - 1];
	return noErr;
}

SInt32 CountTaggedCollectionItems(Collection c, CollectionTag tag)
{
	if (!c)
		return 0;
	std::lock_guard<std::mutex> guard(c->lock);
	return (SInt32) std::count_if(c->items.begin(), c->items.end(), [&](const Item& i) { return i.tag == tag; });
}

OSErr GetTaggedCollectionItem(Collection c, CollectionTag tag, SInt32 whichItem, SInt32* itemSize, void* itemData)
{
	WITH(c);
	Item* item = tagged(c, tag, whichItem, nullptr);
	if (!item)
		return collectionResult(c, guard, collectionIndexRangeErr);
	readData(*item, itemSize, itemData);
	return noErr;
}

OSErr GetTaggedCollectionItemInfo(Collection c, CollectionTag tag, SInt32 whichItem, SInt32* id, SInt32* itemIndex, SInt32* itemSize, SInt32* attributes)
{
	WITH(c);
	SInt32 index = 0;
	Item* item = tagged(c, tag, whichItem, &index);
	if (!item)
		return collectionResult(c, guard, collectionIndexRangeErr);
	if (id)
		*id = item->id;
	report(*item, index, itemIndex, itemSize, attributes);
	return noErr;
}

void PurgeCollection(Collection c, SInt32 whichAttributes, SInt32 matchingAttributes)
{
	if (!c)
		return;
	std::lock_guard<std::mutex> guard(c->lock);
	c->items.erase(std::remove_if(c->items.begin(), c->items.end(), [&](const Item& i) {
		return !locked(i) && (i.attributes & whichAttributes) == (matchingAttributes & whichAttributes);
	}), c->items.end());
}

void PurgeCollectionTag(Collection c, CollectionTag tag)
{
	if (!c)
		return;
	std::lock_guard<std::mutex> guard(c->lock);
	c->items.erase(std::remove_if(c->items.begin(), c->items.end(), [&](const Item& i) { return i.tag == tag && !locked(i); }),
		c->items.end());
}

void EmptyCollection(Collection c)
{
	if (!c)
		return;
	std::lock_guard<std::mutex> guard(c->lock);
	c->items.erase(std::remove_if(c->items.begin(), c->items.end(), [](const Item& i) { return !locked(i); }), c->items.end());
}

#if !__LP64__
CollectionFlattenUPP NewCollectionFlattenUPP(CollectionFlattenProcPtr userRoutine) { return userRoutine; }
CollectionExceptionUPP NewCollectionExceptionUPP(CollectionExceptionProcPtr userRoutine) { return userRoutine; }
void DisposeCollectionFlattenUPP(CollectionFlattenUPP userUPP) { (void) userUPP; }
void DisposeCollectionExceptionUPP(CollectionExceptionUPP userUPP) { (void) userUPP; }

OSErr InvokeCollectionFlattenUPP(SInt32 size, void* data, void* refCon, CollectionFlattenUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(size, data, refCon);
}

OSErr InvokeCollectionExceptionUPP(Collection c, OSErr status, CollectionExceptionUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(c, status);
}

CollectionExceptionUPP GetCollectionExceptionProc(Collection c)
{
	if (!c)
		return nullptr;
	std::lock_guard<std::mutex> guard(c->lock);
	return c->exceptionProc;
}

void SetCollectionExceptionProc(Collection c, CollectionExceptionUPP exceptionProc)
{
	if (!c)
		return;
	std::lock_guard<std::mutex> guard(c->lock);
	c->exceptionProc = exceptionProc;
}

OSErr AddCollectionItemHdl(Collection aCollection, CollectionTag tag, SInt32 id, Handle itemData)
{
	if (!itemData)
		return nilHandleErr;
	const Size size = GetHandleSize(itemData);
	if (MemError() != noErr)
		return MemError();
	return AddCollectionItem(aCollection, tag, id, size, *itemData);
}

OSErr ReplaceIndexedCollectionItemHdl(Collection aCollection, SInt32 index, Handle itemData)
{
	if (!itemData)
		return nilHandleErr;
	const Size size = GetHandleSize(itemData);
	if (MemError() != noErr)
		return MemError();
	return ReplaceIndexedCollectionItem(aCollection, index, size, *itemData);
}

static OSErr copyItemToHandle(Collection collection, std::unique_lock<std::mutex>& guard, const Item& item, Handle destination)
{
	std::vector<unsigned char> data;
	try
	{
		data = item.data;
	}
	catch (const std::bad_alloc&)
	{
		return collectionResult(collection, guard, memFullErr);
	}
	// Resize after releasing the collection lock. The memory manager can call application code.
	guard.unlock();
	if (*destination)
		return PtrToXHand(data.data(), destination, data.size());
	ReallocateHandle(destination, data.size());
	OSErr result = MemError();
	if (result == noErr && !data.empty())
		memcpy(*destination, data.data(), data.size());
	return result;
}

OSErr GetCollectionItemHdl(Collection aCollection, CollectionTag tag, SInt32 id, Handle itemData)
{
	if (!itemData)
		return nilHandleErr;
	WITH(aCollection);
	auto it = find(aCollection, tag, id);
	if (it == aCollection->items.end())
		return collectionResult(aCollection, guard, collectionItemNotFoundErr);
	return copyItemToHandle(aCollection, guard, *it, itemData);
}

OSErr GetIndexedCollectionItemHdl(Collection aCollection, SInt32 index, Handle itemData)
{
	if (!itemData)
		return nilHandleErr;
	WITH(aCollection);
	Item* item = indexed(aCollection, index);
	if (!item)
		return collectionResult(aCollection, guard, collectionIndexRangeErr);
	return copyItemToHandle(aCollection, guard, *item, itemData);
}

// QUIRK: the flattened form, all words big-endian: version 0x00010000, the default attributes of the collection, the item
// count; one entry of tag, ID, attributes and data offset for each item, ordered by tag then ID; for a count above zero the
// size of the data area and in it, in the order the items were added, each item that has data as its length and bytes,
// padded to an even size. The offset names the bytes in that area, and is 0 for an item without data. Observed from the
// output of FlattenCollectionToHdl on Mac OS X 10.14.4 (i386, tier 2). Test: carboncore_collection_stream.
static const UInt32 collectionStreamVersion = 0x00010000;

static void putWord(UInt8* bytes, UInt32 value)
{
	for (unsigned i = 0; i < 4; ++i)
		bytes[i] = value >> (24 - 8 * i);
}

static void appendWord(std::vector<UInt8>& bytes, UInt32 value)
{
	UInt8 word[4];
	putWord(word, value);
	bytes.insert(bytes.end(), word, word + 4);
}

static UInt32 getWord(const UInt8* bytes)
{
	return (UInt32) bytes[0] << 24 | (UInt32) bytes[1] << 16 | (UInt32) bytes[2] << 8 | bytes[3];
}

static OSErr flattenItems(Collection c, CollectionFlattenUPP flattenProc, void* refCon,
	SInt32 whichAttributes, SInt32 matchingAttributes)
{
	try
	{
		std::vector<Item> items;
		SInt32 defaultAttributes;
		{
			std::lock_guard<std::mutex> guard(c->lock);
			defaultAttributes = c->defaultAttributes;
			for (const Item& item : c->items)
				if ((item.attributes & whichAttributes) == (matchingAttributes & whichAttributes))
					items.push_back(item);
		}
		std::vector<UInt8> data;
		std::vector<UInt32> offsets;
		for (const Item& item : items)
		{
			offsets.push_back(item.data.empty() ? 0 : data.size() + 4);
			if (item.data.empty())
				continue;
			appendWord(data, item.data.size());
			data.insert(data.end(), item.data.begin(), item.data.end());
			if (data.size() & 1)
				data.push_back(0);
		}
		std::vector<size_t> order(items.size());
		for (size_t i = 0; i < order.size(); ++i)
			order[i] = i;
		std::sort(order.begin(), order.end(), [&](size_t a, size_t b) {
			return items[a].tag != items[b].tag ? items[a].tag < items[b].tag : items[a].id < items[b].id;
		});

		std::vector<UInt8> stream;
		appendWord(stream, collectionStreamVersion);
		appendWord(stream, defaultAttributes);
		appendWord(stream, items.size());
		for (size_t i : order)
		{
			appendWord(stream, items[i].tag);
			appendWord(stream, items[i].id);
			appendWord(stream, items[i].attributes);
			appendWord(stream, offsets[i]);
		}
		if (!items.empty())
			appendWord(stream, data.size());
		stream.insert(stream.end(), data.begin(), data.end());
		return InvokeCollectionFlattenUPP(stream.size(), stream.data(), refCon, flattenProc);
	}
	catch (const std::bad_alloc&)
	{
		return memFullErr;
	}
}

OSErr FlattenPartialCollection(Collection c, CollectionFlattenUPP flattenProc, void* refCon,
	SInt32 whichAttributes, SInt32 matchingAttributes)
{
	if (!c || !flattenProc)
		return paramErr;
	const OSErr error = flattenItems(c, flattenProc, refCon, whichAttributes, matchingAttributes);
	return error ? reportError(c, error) : error;
}

OSErr FlattenCollection(Collection c, CollectionFlattenUPP flattenProc, void* refCon)
{
	return FlattenPartialCollection(c, flattenProc, refCon, kCollectionPersistenceMask, kCollectionPersistenceMask);
}

static OSErr unflattenItems(Collection c, CollectionFlattenUPP flattenProc, void* refCon)
{
	try
	{
		// QUIRK: the stream replaces what the collection holds, which is emptied also when the stream turns out bad (a
		// wrong version). Unlike Mac OS X, which reads past the end of a short handle, an early end is an error.
		// Observed on Mac OS X 10.14.4 (i386, tier 2). Test: carboncore_collection_stream.
		{
			std::lock_guard<std::mutex> guard(c->lock);
			c->items.clear();
		}
		UInt8 header[12];
		OSErr error = InvokeCollectionFlattenUPP(sizeof(header), header, refCon, flattenProc);
		if (error)
			return error;
		if (getWord(header) != collectionStreamVersion)
			return collectionVersionErr;

		std::vector<Item> incoming;
		std::vector<UInt32> offsets;
		for (UInt32 i = 0, total = getWord(header + 8); i < total; ++i)
		{
			UInt8 entry[16];
			error = InvokeCollectionFlattenUPP(sizeof(entry), entry, refCon, flattenProc);
			if (error)
				return error;
			incoming.push_back({getWord(entry), (SInt32) getWord(entry + 4), (SInt32) getWord(entry + 8), {}});
			offsets.push_back(getWord(entry + 12));
		}

		std::vector<UInt8> data;
		if (!incoming.empty())
		{
			UInt8 word[4];
			error = InvokeCollectionFlattenUPP(sizeof(word), word, refCon, flattenProc);
			if (error)
				return error;
			const UInt32 length = getWord(word);
			if (length > (UInt32) std::numeric_limits<SInt32>::max())
				return collectionVersionErr;
			// Request bounded chunks so a truncated source can fail before allocating its advertised length.
			while (data.size() < length)
			{
				UInt8 chunk[4096];
				auto count = std::min<size_t>(sizeof(chunk), length - data.size());
				error = InvokeCollectionFlattenUPP(count, chunk, refCon, flattenProc);
				if (error)
					return error;
				data.insert(data.end(), chunk, chunk + count);
			}
		}

		std::vector<size_t> order(incoming.size());
		for (size_t i = 0; i < order.size(); ++i)
		{
			order[i] = i;
			const size_t offset = offsets[i];
			if (!offset)
				continue;
			if (offset < 4 || offset > data.size())
				return collectionVersionErr;
			const UInt32 length = getWord(&data[offset - 4]);
			if (length > data.size() - offset)
				return collectionVersionErr;
			incoming[i].data.assign(data.begin() + offset, data.begin() + offset + length);
		}
		// The items are indexed in the order of their data; those without any follow
		std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
			return offsets[a] - 1 < offsets[b] - 1;
		});

		std::lock_guard<std::mutex> guard(c->lock);
		c->defaultAttributes = getWord(header + 4);
		for (size_t i : order)
			c->items.push_back(std::move(incoming[i]));
		return noErr;
	}
	catch (const std::bad_alloc&)
	{
		return memFullErr;
	}
}

OSErr UnflattenCollection(Collection c, CollectionFlattenUPP flattenProc, void* refCon)
{
	if (!c || !flattenProc)
		return paramErr;
	const OSErr error = unflattenItems(c, flattenProc, refCon);
	return error ? reportError(c, error) : error;
}

static OSErr writeCollectionBytes(SInt32 size, void* data, void* refCon)
{
	auto& bytes = *static_cast<std::vector<UInt8>*>(refCon);
	if (size < 0 || bytes.size() + (size_t) size > (size_t) std::numeric_limits<Size>::max())
		return memFullErr;
	const auto* part = static_cast<const UInt8*>(data);
	bytes.insert(bytes.end(), part, part + size);
	return noErr;
}

struct CollectionReader { const UInt8* next; size_t remaining; };

static OSErr readCollectionBytes(SInt32 size, void* data, void* refCon)
{
	auto& reader = *static_cast<CollectionReader*>(refCon);
	if (size < 0 || (size_t) size > reader.remaining)
		return eofErr;
	memcpy(data, reader.next, size);
	reader.next += size;
	reader.remaining -= size;
	return noErr;
}

OSErr FlattenCollectionToHdl(Collection aCollection, Handle flattened)
{
	if (!flattened)
		return nilHandleErr;
	std::vector<UInt8> bytes;
	OSErr error = FlattenCollection(aCollection, writeCollectionBytes, &bytes);
	if (error)
		return error;
	if (*flattened)
		return PtrToXHand(bytes.data(), flattened, bytes.size());
	ReallocateHandle(flattened, bytes.size());
	error = MemError();
	if (!error)
		memcpy(*flattened, bytes.data(), bytes.size());
	return error;
}

OSErr UnflattenCollectionFromHdl(Collection aCollection, Handle flattened)
{
	Size length = GetHandleSize(flattened);
	OSErr error = MemError();
	if (error)
		return error;
	CollectionReader reader{reinterpret_cast<const UInt8*>(*flattened), (size_t) length};
	return UnflattenCollection(aCollection, readCollectionBytes, &reader);
}

Collection GetNewCollection(SInt16 collectionID)
{
	Handle resource = GetResource(0x636c746e, collectionID); // cltn
	if (!resource)
		return nullptr;
	LoadResource(resource);
	Collection collection = nullptr;
	if (ResError() == noErr)
		collection = NewCollection();
	if (collection && UnflattenCollectionFromHdl(collection, resource) != noErr)
	{
		DisposeCollection(collection);
		collection = nullptr;
	}
	ReleaseResource(resource);
	return collection;
}
#endif

}
