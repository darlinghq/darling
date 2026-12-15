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
#include <string.h>
// the library exports the calls only: the templates and the record type stay private
#pragma GCC visibility push(hidden)
#include <algorithm>
#include <memory>
#include <mutex>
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
	item.data.assign((const unsigned char*) itemData, (const unsigned char*) itemData + itemSize);
	return noErr;
}
}

#pragma GCC visibility pop

#define WITH(c) if (!(c)) return paramErr; std::lock_guard<std::mutex> guard((c)->lock)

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
		return writeData(*it, itemSize, itemData);
	Item item;
	item.tag = tag;
	item.id = id;
	item.attributes = c->defaultAttributes;
	OSErr err = writeData(item, itemSize, itemData);
	if (err == noErr)
		c->items.push_back(std::move(item));
	return err;
}

OSErr GetCollectionItem(Collection c, CollectionTag tag, SInt32 id, SInt32* itemSize, void* itemData)
{
	WITH(c);
	auto it = find(c, tag, id);
	if (it == c->items.end())
		return collectionItemNotFoundErr;
	readData(*it, itemSize, itemData);
	return noErr;
}

OSErr RemoveCollectionItem(Collection c, CollectionTag tag, SInt32 id)
{
	WITH(c);
	auto it = find(c, tag, id);
	if (it == c->items.end())
		return collectionItemNotFoundErr;
	if (locked(*it))
		return collectionItemLockedErr;
	c->items.erase(it);
	return noErr;
}

OSErr SetCollectionItemInfo(Collection c, CollectionTag tag, SInt32 id, SInt32 whichAttributes, SInt32 newAttributes)
{
	WITH(c);
	auto it = find(c, tag, id);
	if (it == c->items.end())
		return collectionItemNotFoundErr;
	it->attributes = mergeAttributes(it->attributes, whichAttributes, newAttributes);
	return noErr;
}

OSErr GetCollectionItemInfo(Collection c, CollectionTag tag, SInt32 id, SInt32* itemIndex, SInt32* itemSize, SInt32* attributes)
{
	WITH(c);
	auto it = find(c, tag, id);
	if (it == c->items.end())
		return collectionItemNotFoundErr;
	report(*it, (SInt32) (it - c->items.begin()) + 1, itemIndex, itemSize, attributes);
	return noErr;
}

OSErr ReplaceIndexedCollectionItem(Collection c, SInt32 itemIndex, SInt32 itemSize, const void* itemData)
{
	WITH(c);
	Item* item = indexed(c, itemIndex);
	return item ? writeData(*item, itemSize, itemData) : collectionIndexRangeErr;
}

OSErr GetIndexedCollectionItem(Collection c, SInt32 itemIndex, SInt32* itemSize, void* itemData)
{
	WITH(c);
	Item* item = indexed(c, itemIndex);
	if (!item)
		return collectionIndexRangeErr;
	readData(*item, itemSize, itemData);
	return noErr;
}

OSErr RemoveIndexedCollectionItem(Collection c, SInt32 itemIndex)
{
	WITH(c);
	Item* item = indexed(c, itemIndex);
	if (!item)
		return collectionIndexRangeErr;
	if (locked(*item))
		return collectionItemLockedErr;
	c->items.erase(c->items.begin() + (itemIndex - 1));
	return noErr;
}

OSErr SetIndexedCollectionItemInfo(Collection c, SInt32 itemIndex, SInt32 whichAttributes, SInt32 newAttributes)
{
	WITH(c);
	Item* item = indexed(c, itemIndex);
	if (!item)
		return collectionIndexRangeErr;
	item->attributes = mergeAttributes(item->attributes, whichAttributes, newAttributes);
	return noErr;
}

OSErr GetIndexedCollectionItemInfo(Collection c, SInt32 itemIndex, CollectionTag* tag, SInt32* id, SInt32* itemSize, SInt32* attributes)
{
	WITH(c);
	Item* item = indexed(c, itemIndex);
	if (!item)
		return collectionIndexRangeErr;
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
		return collectionIndexRangeErr;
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
		return collectionIndexRangeErr;
	readData(*item, itemSize, itemData);
	return noErr;
}

OSErr GetTaggedCollectionItemInfo(Collection c, CollectionTag tag, SInt32 whichItem, SInt32* id, SInt32* itemIndex, SInt32* itemSize, SInt32* attributes)
{
	WITH(c);
	SInt32 index = 0;
	Item* item = tagged(c, tag, whichItem, &index);
	if (!item)
		return collectionIndexRangeErr;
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

}
